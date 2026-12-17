#include "ApiCommon.h"
#include "../../BuildGhost.h"
#include "../LuaThing.h"
#include "../../GuardRespawn.h"
#include "../../PlacementList.h"
#include "../../Placement.h"
#include "../../ThingTransform.h"
#include "../../Travel.h"
#include "../../GameFlow.h"
#include "../../menu/SearchList.h"
#include "../../menu/WorldParts.h"
#include "../../WorldActions.h"
#include "../../menu/MakeParts.h"
#include "../../menu/NearParts.h"
#include "../../menu/VillageParts.h"
#include "../../../fable/ThingSearchTools.h"
#include <map>

// The world: what is in it, villages, effects and saved arrangements

namespace Api {

namespace {

CThing *ThingOf(CTCVillage *village) { return reinterpret_cast<CTCBase *>(village)->m_pParentThing; }

int Region(lua_State *L) {
  World(L);
  lua_pushstring(L, LuaThing::RegionName().c_str());
  return 1;
}

int AdvanceTime(lua_State *L) {
  const float hour = static_cast<float>(Number(L, 2, "hour"));
  const float seconds = static_cast<float>(Number(L, 3, "seconds"));
  // the game counts the hour down to the day with a loop
  if (hour < 0 || hour > 24)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "hour");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "advance_time", [&] { script->FastForwardTimeTo(hour, seconds); });
  return 0;
}

// pushes every thing of the world the test takes
template <typename Test> void Collect(lua_State *L, Test test) {
  CThingSearchTools *search = World(L)->GetThingSearchTools();
  lua_newtable(L);
  lua_Integer count = 0;
  ForEachInList(search ? search->PeekClassList() : nullptr, 100000, [&](CThing *thing) {
    if (test(thing)) {
      LuaThing::Push(L, thing);
      lua_rawseti(L, -2, ++count);
    }
    return true;
  });
}

int Find(lua_State *L) {
  const std::string name = String(L, 2, "definition");
  Collect(L, [&](CThing *thing) { return _stricmp(LuaThing::DefName(thing).c_str(), name.c_str()) == 0; });
  return 1;
}

bool IsCreature(const std::string &name) {
  for (const auto &entry : crt_dir) {
    if (entry.second.original == name)
      return true;
  }
  return false;
}

// world:nearby([{radius=, kind="creature"|"object"}]), around the hero
int Nearby(lua_State *L) {
  const float radius = static_cast<float>(Field(L, 2, "radius", 20.0));
  std::string kind;
  if (Option(L, 2, "kind")) {
    kind = String(L, -1, "kind");
    lua_pop(L, 1);
  }
  if (!kind.empty() && kind != "creature" && kind != "object")
    Fail(L, "bad_value", "api_no_option", "no option '%1'", kind);
  CThing *hero = Hero(L);
  const CVector *center = hero->GetPosition();
  if (!center)
    Unavailable(L);
  const CVector at = *center;
  Collect(L, [&](CThing *thing) {
    const CVector *position = thing == hero ? nullptr : thing->GetPosition();
    if (!position)
      return false;
    const float x = position->X - at.X, y = position->Y - at.Y, z = position->Z - at.Z;
    if (x * x + y * y + z * z > radius * radius)
      return false;
    return kind.empty() || IsCreature(LuaThing::DefName(thing)) == (kind == "creature");
  });
  return 1;
}

void PushList(lua_State *L, const std::vector<CThing *> &things, const char *cls) {
  lua_createtable(L, static_cast<int>(things.size()), 0);
  lua_Integer count = 0;
  for (CThing *thing : things) {
    LuaThing::Push(L, thing, cls);
    lua_rawseti(L, -2, ++count);
  }
}

const char *const kinds[] = {"not_human", "child", "adult", "elderly", "bandit", "guard", "trader", "hero"};

// world:creatures([{kind=, dead=}]), the list of the menu's creatures nearby
int Creatures(lua_State *L) {
  int kind = -1;
  if (Option(L, 2, "kind")) {
    const std::string name = String(L, -1, "kind");
    lua_pop(L, 1);
    for (int i = 0; i < 8; i++) {
      if (name == kinds[i])
        kind = i;
    }
    if (kind < 0)
      Fail(L, "bad_value", "api_no_option", "no option '%1'", name);
  }
  const bool dead = Flag(L, 2, "dead", true);
  CWorld *world = World(L);
  std::vector<CThing *> creatures;
  GetRegionThings(1, creatures);
  if (dead) {
    std::vector<CThing *> sorted = creatures;
    std::sort(sorted.begin(), sorted.end());
    for (CThing *body : GetRegionDeadCreatures(world->GetThingSearchTools()))
      if (!std::binary_search(sorted.begin(), sorted.end(), body))
        creatures.push_back(body);
  }
  creatures.erase(std::remove_if(creatures.begin(), creatures.end(),
                                 [&](CThing *creature) {
                                   const bool body = IsDeadOrBody(creature);
                                   // the menu filters only the living
                                   return (body && !dead) || (kind >= 0 && (body || !PassesFilter(creature, kind)));
                                 }),
                  creatures.end());
  PushList(L, creatures, "Creature");
  return 1;
}

int Buildings(lua_State *L) {
  World(L);
  PushList(L, GetRegionThings(3), "Building");
  return 1;
}

int Objects(lua_State *L) {
  World(L);
  PushList(L, GetRegionThings(5), nullptr);
  return 1;
}

// world:create(definition, pos [, {count=, faction=, follower=}])
int Create(lua_State *L) {
  const std::string name = String(L, 2, "definition");
  CVector position = GameVector(L, 3, "pos");
  World(L);
  const bool creature = IsCreature(name);
  if (!creature && !object_original_to_id.count(name))
    Unknown(L, name);
  const int id = DefIndex(name.c_str());
  if (id <= 0)
    Unknown(L, name);
  if (!ThingTransform::Valid(position))
    Fail(L, "unavailable", "api_cant_move", "can't move there: the map is not loaded");

  SpawnRequest request = {};
  request.id = id;
  request.count = static_cast<int>(Field(L, 4, "count", 1));
  if (request.count < 1 || request.count > 50)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "count");
  request.follower = Flag(L, 4, "follower", false);
  if (Option(L, 4, "faction")) {
    request.faction = String(L, -1, "faction");
    lua_pop(L, 1);
  }
  request.advanced = !request.faction.empty();

  CThing *hero = Game::Hero();
  if (request.count > 1)
    lua_createtable(L, request.count, 0);
  for (int i = 1; i <= request.count; i++) {
    CThing *made = creature ? CreateCreature(id, &position, 0)
                            : CreateThing(id, &position, 0, 0, 0, const_cast<char *>("obj"));
    if (creature && made && hero && (request.advanced || request.follower))
      SetUpSpawned(made, hero, request);
    LuaThing::Push(L, made);
    if (request.count > 1)
      lua_rawseti(L, -2, i);
  }
  return 1;
}

bool IsBuilding(const std::string &name) {
  for (const auto &entry : building_dir) {
    if (entry.second.original == name)
      return true;
  }
  return false;
}

// kept out of the savegame and written to the layout, as what the editor places
int Place(lua_State *L) {
  const std::string name = String(L, 2, "definition");
  ThingTransform::State state = {};
  state.position = GameVector(L, 3, "pos");
  state.orientation.Forward = CVector(0, 1, 0);
  state.orientation.Up = CVector(0, 0, 1);
  if (Option(L, 4, "facing")) {
    state.orientation.Forward = GameVector(L, -1, "facing");
    lua_pop(L, 1);
  }
  World(L);
  const bool creature = IsCreature(name);
  if (!creature && !IsBuilding(name) && !object_original_to_id.count(name))
    Unknown(L, name);
  if (!ThingTransform::Valid(state.position))
    Fail(L, "unavailable", "api_cant_move", "can't move there: the map is not loaded");
  CThing *made = BuildGhost::Spawn(name, creature, state);
  if (!made)
    Refused(L);
  Placement::Placed(made, creature ? 1 : 5);
  LuaThing::Push(L, made);
  return 1;
}

int CreateOrb(lua_State *L) {
  const CVector position = GameVector(L, 2, "pos");
  const int experience = Integer(L, 3, "experience");
  if (experience < 0 || experience > 100000000)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "experience");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "create_orb", [&] { script->CreateExperienceOrb(position, experience); });
  return 0;
}

// the game has no getter of the delay, what was set is answered
int spawnDelay = 0;

int SpawnDelay(lua_State *L) {
  lua_pushinteger(L, spawnDelay);
  return 1;
}
int SetSpawnDelay(lua_State *L) {
  const int frames = Integer(L, 2, "creature_spawn_delay");
  if (frames < 0 || frames > 100000)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "creature_spawn_delay");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "creature_spawn_delay", [&] { script->SetCreatureCreationDelayFrames(frames); });
  spawnDelay = frames;
  return 0;
}
int ResetSpawnDelay(lua_State *L) {
  CGameScriptInterface *script = Script(L);
  Guarded(L, "creature_spawn_delay", [&] { script->ResetCreatureCreationDelayFrames(); });
  spawnDelay = 0;
  return 0;
}

// the villages loaded now
std::vector<CThing *> Villages() {
  std::vector<CThing *> list;
  CWorld *world = Game::World();
  CThingSearchTools *search = world ? world->GetThingSearchTools() : nullptr;
  ForEachInList(search ? search->PeekClassList() : nullptr, 100000, [&](CThing *thing) {
    if (thing->HasTC(TCI_VILLAGE))
      list.push_back(thing);
    return true;
  });
  return list;
}

std::string VillageId(int i) {
  const std::vector<CThing *> list = Villages();
  const std::string id = IdOf(LuaThing::DefName(list[i]).c_str(), "VILLAGE_");
  int before = 0;
  for (int k = 0; k < i; k++)
    before += IdOf(LuaThing::DefName(list[k]).c_str(), "VILLAGE_") == id;
  return before ? id + "_" + std::to_string(before + 1) : id;
}

// the village of the object: an entry of the set or the one the hero is in
CTCVillage *Village(lua_State *L) {
  const Object &self = *Test(L, 1);
  if (self.item < 0) {
    CTCVillage *village = NearestVillage();
    if (!village)
      Fail(L, "unavailable", "api_no_village", "there is no village near the hero");
    return village;
  }
  const std::vector<CThing *> list = Villages();
  if (self.item >= static_cast<int>(list.size()))
    Fail(L, "gone", "api_gone", "this object is gone");
  return static_cast<CTCVillage *>(static_cast<void *>(list[self.item]->GetTC(TCI_VILLAGE)));
}

int HasVillage(lua_State *L) {
  lua_pushboolean(L, Game::World() && NearestVillage() != nullptr);
  return 1;
}

// the game keeps no getter of the guards, what was set is answered
std::map<CTCVillage *, bool> guards;

int Guards(lua_State *L) {
  CTCVillage *village = Village(L);
  const auto found = guards.find(village);
  lua_pushboolean(L, found == guards.end() || found->second);
  return 1;
}
int SetGuards(lua_State *L) {
  CTCVillage *village = Village(L);
  const bool on = Boolean(L, 2, "guards");
  Guarded(L, "guards", [&] { village->EnableGuards(on); });
  guards[village] = on;
  return 0;
}

int GuardLevel(lua_State *L) {
  CTCVillage *village = Village(L);
  CGuardRespawns respawns;
  if (!village->GetGuardRespawns(&respawns))
    Unavailable(L);
  lua_pushinteger(
      L, 1 + GuardTierFromCount(respawns.quantities, respawns.tiers, village->GetGuardRespawnCount()));
  return 1;
}
int SetGuardLevel(lua_State *L) {
  CTCVillage *village = Village(L);
  const int level = Integer(L, 2, "guard_level");
  CGuardRespawns respawns;
  if (!village->GetGuardRespawns(&respawns))
    Unavailable(L);
  if (level < 1 || level > respawns.tiers)
    Fail(L, "out_of_range", "api_level", "levels go from 0 to %1", std::to_string(respawns.tiers));
  village->SetGuardRespawnCount(GuardCountForTier(respawns.quantities, respawns.tiers, level - 1));
  return 0;
}

const char *const attitudes[] = {"neutral", "hostile", "friendly"};

int Attitude(lua_State *L) {
  const int stance = Village(L)->GetStanceToHero();
  lua_pushstring(L, stance >= 0 && stance < 3 ? attitudes[stance] : "neutral");
  return 1;
}
int SetAttitude(lua_State *L) {
  CTCVillage *village = Village(L);
  const std::string name = String(L, 2, "attitude");
  int chosen = -1;
  for (int i = 0; i < 3; i++) {
    if (name == attitudes[i])
      chosen = i;
  }
  if (chosen < 0)
    Fail(L, "bad_value", "api_no_option", "no option '%1'", name);
  CThing *thing = ThingOf(village);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "attitude",
          [&] { script->SetVillageAttitude(thing, static_cast<EScriptVillageAttitude>(chosen)); });
  return 0;
}

int Wanted(lua_State *L) {
  lua_pushboolean(L, Village(L)->IsHeroWanted());
  return 1;
}

int GuardsSpawned(lua_State *L) {
  CTCVillage *village = Village(L);
  CGuardRespawns respawns;
  if (!village->GetGuardRespawns(&respawns))
    Unavailable(L);
  lua_pushinteger(L, village->GetGuardRespawnCount());
  return 1;
}

// the village the residents are of, null if it is gone; -1 is the one the hero is in
CTCVillage *VillageAt(int index) {
  if (!Game::World())
    return nullptr;
  if (index < 0)
    return NearestVillage();
  const std::vector<CThing *> list = Villages();
  if (index >= static_cast<int>(list.size()))
    return nullptr;
  return static_cast<CTCVillage *>(static_cast<void *>(list[index]->GetTC(TCI_VILLAGE)));
}

// in the order of the definitions, the same whatever the language is
std::vector<Resident> Residents(int owner) {
  std::vector<Resident> residents;
  if (CTCVillage *village = VillageAt(owner))
    ListResidents(village, residents);
  std::sort(residents.begin(), residents.end(),
            [](const Resident &a, const Resident &b) { return a.internal < b.internal; });
  return residents;
}

Resident Entry(lua_State *L) {
  const Object &self = *Test(L, 1);
  const std::vector<Resident> residents = Residents(self.owner);
  if (self.item >= static_cast<int>(residents.size()))
    Fail(L, "gone", "api_gone", "this object is gone");
  return residents[self.item];
}

int Here(lua_State *L) {
  const int here = Entry(L).here;
  lua_pushinteger(L, here);
  return 1;
}

int Enabled(lua_State *L) {
  const bool on = Entry(L).on;
  lua_pushboolean(L, on);
  return 1;
}
int SetEnabled(lua_State *L) {
  const bool on = Boolean(L, 2, "enabled");
  const std::string definition = Entry(L).internal;
  CTCVillage *village = VillageAt(Test(L, 1)->owner);
  CCharString name(const_cast<char *>(definition.c_str()));
  Guarded(L, "resident", [&] { village->EnableVillagerDefTypes(on, &name); });
  return 0;
}

int ClearCrimes(lua_State *L) {
  CTCVillage *village = Village(L);
  Guarded(L, "clear_crimes", [&] { village->ClearCrimes(); });
  return 0;
}

int SwitchResident(lua_State *L, bool enable) {
  CTCVillage *village = Village(L);
  const std::string definition = String(L, 2, "definition");
  if (DefIndex(definition.c_str()) <= 0)
    Unknown(L, definition);
  CCharString name(const_cast<char *>(definition.c_str()));
  Guarded(L, "resident", [&] { village->EnableVillagerDefTypes(enable, &name); });
  return 0;
}
int DisableResident(lua_State *L) { return SwitchResident(L, false); }
int EnableResident(lua_State *L) { return SwitchResident(L, true); }

int Repopulate(lua_State *L) {
  CThing *thing = ThingOf(Village(L));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "repopulate", [&] { script->RepopulateVillage(thing); });
  return 0;
}

int Hide(lua_State *L) {
  CTCVillage *village = Village(L);
  Guarded(L, "hide", [&] { village->SetVillageLimbo(1); });
  return 0;
}

int MarkerPos(lua_State *L) {
  float at[3];
  if (!Travel::MarkerPosition(at))
    Fail(L, "unavailable", "api_no_marker", "there is no marker");
  PushVector(L, at[0], at[1], at[2]);
  return 1;
}

int MarkerFailed(lua_State *L) {
  lua_pushboolean(L, Travel::MarkerFailed());
  return 1;
}

int BedsOpened(lua_State *L) {
  lua_pushinteger(L, GameFlow::OpenedBeds());
  return 1;
}
int Beds(lua_State *L) {
  lua_pushinteger(L, GameFlow::TotalBeds());
  return 1;
}
int Followers(lua_State *L) {
  lua_pushinteger(L, Travel::Followers());
  return 1;
}

// ---- places and portals

// as the buttons of the travel section: not while a region is being loaded
int GoTo(lua_State *L, const std::string &name) {
  Hero(L);
  World(L);
  if (GetMenu().m_bForceLoadRegion)
    Refused(L);
  TeleportToSite(name);
  return Applied(L);
}

int GoToPlace(lua_State *L) { return GoTo(L, szHolySites[Test(L, 1)->item]); }

int GoToName(lua_State *L) {
  const std::string name = GameText(L, 2, "name");
  if (name.empty())
    Fail(L, "bad_value", "api_need_text", "a text is needed here");
  return GoTo(L, name);
}

// the gates are looked for in the world each time
int PortalIndex(lua_State *L) {
  CWorld *world = World(L);
  const int portal = Test(L, 1)->item;
  Travel::ScanPortals(world);
  if (Travel::PortalState(portal) < 0)
    Fail(L, "unavailable", "api_no_portal", "the gate is not found in the world");
  return portal;
}

int PortalOpen(lua_State *L) {
  lua_pushboolean(L, Travel::PortalState(PortalIndex(L)) > 0);
  return 1;
}
int SetPortalOpen(lua_State *L) {
  const bool open = Boolean(L, 2, "open");
  const int portal = PortalIndex(L);
  WorldActions::Queue([portal, open](CWorld *world) { Travel::SetPortal(world, portal, open); });
  return Applied(L);
}

int SealPos(lua_State *L) {
  CGameScriptInterface *script = Script(L);
  CVector position = {};
  Guarded(L, "guild_seal", [&] { script->GetGuildSealRecallPos(&position); });
  PushVector(L, position.X, position.Y, position.Z);
  return 1;
}
int SealAngle(lua_State *L) {
  CGameScriptInterface *script = Script(L);
  float angle = 0;
  Guarded(L, "guild_seal", [&] { angle = script->GetGuildSealRecallAngleXY(); });
  lua_pushnumber(L, angle);
  return 1;
}
int SetSeal(lua_State *L) {
  const CVector position = GameVector(L, 2, "pos");
  const float angle = static_cast<float>(Number(L, 3, "angle"));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "guild_seal", [&] { script->SetGuildSealRecallLocation(&position, angle); });
  return 0;
}

// world.effects:create(name, target), at a point or where a thing stands
int CreateEffect(lua_State *L) {
  const std::string name = String(L, 2, "name");
  CVector position;
  if (CThing *thing = LuaThing::Find(L, 3)) {
    const CVector *at = thing->GetPosition();
    if (!at)
      Unavailable(L);
    position = *at;
  } else {
    position = GameVector(L, 3, "target");
  }
  World(L);
  if (FableMenu::ms_bDisableCreateParticle)
    Unavailable(L);
  bool known = true;
  CThing *effect = CreateEffectNow(name, position, known);
  if (!known)
    Unknown(L, name);
  if (!effect)
    Unavailable(L);
  LuaThing::Push(L, effect, "Effect");
  return 1;
}

// null once it has played out or was removed
CThing *Effect(lua_State *L) {
  CThing *effect = LuaThing::Find(L, 1);
  return effect && effect->isThingAlive() ? effect : nullptr;
}

int EffectValid(lua_State *L) {
  lua_pushboolean(L, Effect(L) != nullptr);
  return 1;
}

int RemoveEffect(lua_State *L) {
  if (CThing *effect = Effect(L))
    effect->Kill(false);
  return 0;
}

std::string LayoutName(lua_State *L) {
  const std::string name = String(L, 2, "name");
  if (!PlacementList::ValidName(name.c_str()))
    Fail(L, "bad_value", "api_bad_name", "'%1' is not a good name for a file", name);
  return name;
}

int SaveLayout(lua_State *L) {
  if (!Placement::Save(LayoutName(L)))
    Fail(L, "unavailable", "api_cant_save", "the file can't be written");
  return 0;
}

int LoadLayout(lua_State *L) {
  const std::string name = LayoutName(L);
  World(L);
  if (!Placement::Exists(name))
    Unknown(L, name);
  if (!Placement::Load(name))
    Refused(L);
  return 0;
}

int LayoutShownName(lua_State *L) {
  lua_pushstring(L, Placement::Name().c_str());
  return 1;
}
int LayoutCount(lua_State *L) {
  lua_pushinteger(L, Placement::Count());
  return 1;
}
int LayoutUnsaved(lua_State *L) {
  lua_pushboolean(L, Placement::Unsaved());
  return 1;
}

void RegisterSources() {
  Items places;
  places.count = [](int) { return static_cast<int>(IM_ARRAYSIZE(szHolySites)); };
  places.id = [](int, int i) { return IdOf(szHolySites[i], ""); };
  places.name = [](int, int i) { return ListName(holysites_dir, szHolySites[i]); };
  places.definition = [](int, int i) { return std::string(szHolySites[i]); };
  Source("places", places);

  Items portals;
  portals.count = [](int) { return Travel::numPortals; };
  portals.id = [](int, int i) { return std::string(Travel::portals[i].key); };
  portals.name = [](int, int i) {
    return GetLang().ReadString("Portals", Travel::portals[i].key, Travel::portals[i].name);
  };
  Source("portals", portals);

  Items villages;
  villages.count = [](int) { return static_cast<int>(Villages().size()); };
  villages.id = [](int, int i) { return VillageId(i); };
  villages.name = [](int, int i) { return VillageId(i); };
  villages.definition = [](int, int i) { return LuaThing::DefName(Villages()[i]); };
  Source("villages", villages);

  Items residents;
  residents.count = [](int owner) { return static_cast<int>(Residents(owner).size()); };
  residents.id = [](int owner, int i) { return IdOf(Residents(owner)[i].internal.c_str(), "CREATURE_"); };
  residents.name = [](int owner, int i) { return Residents(owner)[i].name; };
  residents.definition = [](int owner, int i) { return Residents(owner)[i].internal; };
  Source("residents", residents);
}

} // namespace

void RegisterWorld() {
  RegisterSources();
  Bind("world_region", {Region});
  Bind("world_advance_time", {nullptr, nullptr, AdvanceTime});
  Bind("world_find", {nullptr, nullptr, Find});
  Bind("world_nearby", {nullptr, nullptr, Nearby});
  Bind("world_create", {nullptr, nullptr, Create});
  Bind("world_create_orb", {nullptr, nullptr, CreateOrb});
  Bind("world_spawn_delay", {SpawnDelay, SetSpawnDelay, nullptr, ResetSpawnDelay});
  Bind("world_village", {HasVillage});
  Bind("village_guards", {Guards, SetGuards});
  Bind("village_guard_level", {GuardLevel, SetGuardLevel});
  Bind("village_attitude", {Attitude, SetAttitude});
  Bind("village_clear_crimes", {nullptr, nullptr, ClearCrimes});
  Bind("village_disable_resident", {nullptr, nullptr, DisableResident});
  Bind("village_enable_resident", {nullptr, nullptr, EnableResident});
  Bind("village_repopulate", {nullptr, nullptr, Repopulate});
  Bind("village_hide", {nullptr, nullptr, Hide});
  Bind("marker_pos", {MarkerPos});
  Bind("marker_failed", {MarkerFailed});
  Bind("world_beds_opened", {BedsOpened});
  Bind("world_beds", {Beds});
  Bind("hero_followers", {Followers});
  Bind("places_go", {nullptr, nullptr, GoToName});
  Bind("place_go", {nullptr, nullptr, GoToPlace});
  Bind("portal_open", {PortalOpen, SetPortalOpen});
  Bind("seal_pos", {SealPos});
  Bind("seal_angle", {SealAngle});
  Bind("seal_set", {nullptr, nullptr, SetSeal});
  Bind("effects_create", {nullptr, nullptr, CreateEffect});
  Bind("world_creatures", {nullptr, nullptr, Creatures});
  Bind("world_buildings", {nullptr, nullptr, Buildings});
  Bind("world_objects", {nullptr, nullptr, Objects});
  Bind("village_wanted", {Wanted});
  Bind("village_guards_spawned", {GuardsSpawned});
  Bind("resident_here", {Here});
  Bind("resident_enabled", {Enabled, SetEnabled});
  Bind("effect_valid", {EffectValid});
  Bind("effect_remove", {nullptr, nullptr, RemoveEffect});
  Bind("layouts_save", {nullptr, nullptr, SaveLayout});
  Bind("layouts_load", {nullptr, nullptr, LoadLayout});
  Bind("layouts_name", {LayoutShownName});
  Bind("layouts_count", {LayoutCount});
  Bind("layouts_unsaved", {LayoutUnsaved});
  Bind("world_place", {nullptr, nullptr, Place});
}

} // namespace Api
