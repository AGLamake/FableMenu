#include "ApiCommon.h"
#include "../../WorldActions.h"
#include "../../HeroOpinion.h"
#include "../LuaThing.h"
#include "../../DoorLocks.h"
#include "../../MapMarks.h"
#include "../../Sounds.h"
#include "../../ui/SoundList.h"
#include "../../ThingTransform.h"
#include "../../menu/NearParts.h"
#include "../../../fable/ThingComponents/Enemy.h"
#include "../../../gui/log.h"
#include <Windows.h>

namespace Api {

bool RunGuarded(lua_State *L, const char *name, void (*call)(void *), void *data) {
  if (LuaGuard::Run(call, data))
    return true;
  LogError("Lua: %s crashed", name);
  Fail(L, "unavailable", "api_crashed", "game call crashed, save into a new slot and restart the game");
  return false;
}

std::string GameText(lua_State *L, int index, const char *name) {
  const std::string text = String(L, index, name);
  wchar_t wide[1024] = {};
  char ansi[1024] = {};
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide, 1023);
  WideCharToMultiByte(CP_ACP, 0, wide, -1, ansi, 1023, nullptr, nullptr);
  return ansi;
}

std::string IdOf(const char *definition, const char *prefix, const char *suffix) {
  std::string id = definition;
  if (!id.compare(0, strlen(prefix), prefix))
    id.erase(0, strlen(prefix));
  const size_t tail = strlen(suffix);
  if (tail && id.size() > tail && !id.compare(id.size() - tail, tail, suffix))
    id.erase(id.size() - tail);
  for (char &c : id)
    c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  return id;
}

namespace {

CThing *Self(lua_State *L) { return LuaThing::Check(L, 1); }

int Health(lua_State *L) {
  lua_pushnumber(L, Self(L)->m_fHealth);
  return 1;
}
int SetHealth(lua_State *L) {
  Self(L)->m_fHealth = static_cast<float>(Number(L, 2, "health"));
  return 0;
}
int MaxHealth(lua_State *L) {
  lua_pushnumber(L, Self(L)->m_fMaxHealth);
  return 1;
}
int SetMaxHealth(lua_State *L) {
  Self(L)->m_fMaxHealth = static_cast<float>(Number(L, 2, "max_health"));
  return 0;
}

int Pos(lua_State *L) {
  const CVector *position = Self(L)->GetPosition();
  if (!position)
    lua_pushnil(L);
  else
    PushVector(L, position->X, position->Y, position->Z);
  return 1;
}
int SetPos(lua_State *L) {
  CThing *thing = Self(L);
  if (!ThingTransform::MoveTo(thing, GameVector(L, 2, "pos")))
    Fail(L, "unavailable", "api_cant_move", "can't move there: the map is not loaded");
  return 0;
}

int Definition(lua_State *L) {
  lua_pushstring(L, LuaThing::DefName(Self(L)).c_str());
  return 1;
}

// the name the menu shows, the definition without one
int Name(lua_State *L) {
  const std::string definition = LuaThing::DefName(Self(L));
  const std::string *translated = TranslationOf(crt_dir, definition);
  if (!translated)
    translated = TranslationOf(object_dir, definition);
  lua_pushstring(L, translated ? translated->c_str() : definition.c_str());
  return 1;
}

int Valid(lua_State *L) {
  lua_pushboolean(L, LuaThing::Find(L, 1) != nullptr);
  return 1;
}

int Mark(lua_State *L) {
  lua_pushboolean(L, MapMarks::Pinned(Self(L)));
  return 1;
}
int SetMark(lua_State *L) {
  MapMarks::Pin(Self(L), Boolean(L, 2, "map_mark"));
  return 0;
}

CTCHaste *Haste(lua_State *L) {
  CTCHaste *haste = (CTCHaste *)Self(L)->GetTC(TCI_HASTE);
  if (!haste)
    Unavailable(L);
  return haste;
}

int Speed(lua_State *L) {
  lua_pushnumber(L, Haste(L)->GetActionSpeedMultiplier());
  return 1;
}
int SetSpeed(lua_State *L) {
  CTCHaste *haste = Haste(L);
  const float speed = static_cast<float>(Number(L, 2, "speed"));
  if (speed <= 0)
    Fail(L, "out_of_range", "api_positive", "'%1' has to be above zero", "speed");
  CThing *thing = Self(L);
  haste->UnsetActionSpeedMultiplier(thing);
  haste->SetActionSpeedMultiplier(thing, speed);
  return 0;
}

// the game has no getter, so what the script set is answered
int Killable(lua_State *L) {
  lua_pushboolean(L, LuaThing::Killable(L, 1));
  return 1;
}
int SetKillable(lua_State *L) {
  CThing *thing = Self(L);
  const bool killable = Boolean(L, 2, "killable");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "killable", [&] { script->EntitySetAsKillable(thing, killable); });
  LuaThing::SetKillable(L, 1, killable);
  return 0;
}

int Kill(lua_State *L) {
  CThing *thing = Self(L);
  thing->m_fHealth = 0;
  return 0;
}

int Opinion(lua_State *L) {
  CThing *thing = Self(L);
  const int kind = Integer(L, 2, "kind");
  if (kind < 0 || kind >= OPINION_LAST)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "kind");
  CGameScriptInterface *script = Script(L);
  float value = 0;
  Guarded(L, "opinion",
          [&] { value = script->EntityGetOpinionOfPlayer(thing, static_cast<EOpinion>(kind)); });
  lua_pushnumber(L, value);
  return 1;
}

int PostDeed(lua_State *L) {
  CThing *doer = Self(L);
  const int deed = Integer(L, 2, "deed");
  if (deed < 1 || deed > OPINION_DEED_TYPE_RECEIVE_GIFT_OFFENSIVE)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "deed");
  CThing *recipient = LuaThing::Check(L, 3);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "post_deed", [&] {
    script->EntityPostOpinionDeedToRecipient(doer, static_cast<EOpinionDeedType>(deed), recipient);
  });
  return 0;
}

// the attitude object keeps its creature
int AttitudeId(lua_State *L) {
  CThing *thing = Self(L);
  CGameScriptInterface *script = Script(L);
  int attitude = 0;
  Guarded(L, "attitude", [&] { attitude = script->EntityGetOpinionAttitudeToPlayer(thing); });
  lua_pushinteger(L, attitude);
  return 1;
}

int AttitudeName(lua_State *L) {
  CThing *thing = Self(L);
  CGameScriptInterface *script = Script(L);
  CCharString result;
  Guarded(L, "attitude_name", [&] { script->EntityGetOpinionAttitudeToPlayerAsString(thing, &result); });
  const char *name = result.GetStringData();
  lua_pushstring(L, name ? name : "");
  return 1;
}

void Move(lua_State *L, CThing *thing, CThing *to) {
  const CVector *position = to->GetPosition();
  if (!position || !ThingTransform::MoveTo(thing, *position))
    Fail(L, "unavailable", "api_cant_move", "can't move there: the map is not loaded");
}

int Bring(lua_State *L) {
  Move(L, Self(L), Hero(L));
  return 0;
}
int TeleportHero(lua_State *L) {
  Move(L, Hero(L), Self(L));
  return 0;
}

int Dead(lua_State *L) {
  lua_pushboolean(L, IsDeadOrBody(Self(L)));
  return 1;
}

// the dot of the list of creatures nearby
int Stance(lua_State *L, bool enemy) {
  CThing *creature = Self(L);
  CThing *hero = Hero(L);
  bool result = false;
  if (creature != hero && creature->HasTC(TCI_ENEMY) && hero->HasTC(TCI_ENEMY)) {
    const bool hostile = ((CTCEnemy *)creature->GetTC(TCI_ENEMY))->IsEnemyOf(hero);
    result = enemy ? hostile : !hostile && CTCEnemy::AreThingsAllies(creature, hero);
  }
  lua_pushboolean(L, result);
  return 1;
}
int Enemy(lua_State *L) { return Stance(L, true); }
int Ally(lua_State *L) { return Stance(L, false); }

int SetEnemy(lua_State *L) {
  const bool enemy = Boolean(L, 2, "enemy");
  CThing *creature = Self(L);
  if (!HeroOpinion::CanFight(creature))
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  WorldActions::QueueOnThing(creature,
                             [enemy](CWorld *, CThing *creature) { HeroOpinion::SetEnemy(creature, enemy); });
  return Applied(L);
}

int Replace(lua_State *L) {
  CThing *body = Self(L);
  if (!IsDeadOrBody(body))
    Fail(L, "unavailable", "api_not_body", "only a body can be replaced");
  ReplaceDeadCreature(body);
  return 0;
}

struct Started {
  unsigned id;
  std::string name;
  bool looped;
};

void Release(void *data) { delete static_cast<Started *>(data); }

const Started &SoundOf(lua_State *L) { return *static_cast<const Started *>(Check(L, 1, "Sound").data); }

// thing:play_sound(name [, volume]), the list knows which ones go round
int PlaySound(lua_State *L) {
  CThing *thing = Self(L);
  const std::string name = String(L, 2, "name");
  const float volume = lua_isnoneornil(L, 3) ? 1.0f : static_cast<float>(Number(L, 3, "volume"));
  if (volume < 0.0f || volume > 1.0f)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "volume");
  World(L);
  if (!Sounds::Install())
    Unavailable(L);
  if (!Sounds::Available(name))
    Unknown(L, name);
  bool looped = false;
  for (const SoundList::Row *row : SoundList::Looped())
    looped = looped || row->tag == name;
  unsigned id = 0;
  Guarded(L, "play_sound", [&] { id = Sounds::Start(thing, name, looped, volume); });
  if (!id)
    Fail(L, "unavailable", "api_no_part", "this object can't do that");
  Push(L, "Sound", new Started{id, name, looped}, Release);
  return 1;
}

int SoundName(lua_State *L) {
  lua_pushstring(L, SoundOf(L).name.c_str());
  return 1;
}
int SoundLooped(lua_State *L) {
  lua_pushboolean(L, SoundOf(L).looped);
  return 1;
}
int StopSound(lua_State *L) {
  const unsigned id = SoundOf(L).id;
  Guarded(L, "stop_sound", [id] { Sounds::StopStarted(id); });
  return 0;
}

CTCBuyableHouse *House(lua_State *L) {
  CThing *building = Self(L);
  if (!building->HasTC(TCI_BUYABLE_HOUSE))
    Fail(L, "unavailable", "api_not_house", "this building is not a house");
  return (CTCBuyableHouse *)building->GetTC(TCI_BUYABLE_HOUSE);
}

int IsHouse(lua_State *L) {
  lua_pushboolean(L, Self(L)->HasTC(TCI_BUYABLE_HOUSE));
  return 1;
}
int IsShop(lua_State *L) {
  lua_pushboolean(L, Self(L)->HasTC(TCI_SHOP));
  return 1;
}
int Occupied(lua_State *L) {
  lua_pushboolean(L, House(L)->isBuildingBeingUsed(0));
  return 1;
}
int Owned(lua_State *L) {
  lua_pushboolean(L, House(L)->IsOwnedByPlayer());
  return 1;
}
int Own(lua_State *L) {
  CTCBuyableHouse *house = House(L);
  Guarded(L, "own", [&] { house->SetOwnedByPlayer(true); });
  return 0;
}
int Rent(lua_State *L) {
  CTCBuyableHouse *house = House(L);
  Guarded(L, "rent", [&] { house->SetRented(true); });
  return 0;
}
int Evict(lua_State *L) {
  CTCBuyableHouse *house = House(L);
  Guarded(L, "evict", [&] { house->Evict(); });
  return 0;
}

DoorLocks::State Doors(lua_State *L, CThing *building) {
  const DoorLocks::State doors = DoorLocks::Read(building);
  if (doors.reason == DoorLockRule::noDoors)
    Fail(L, "unavailable", "api_no_doors", "this building has no doors to lock");
  return doors;
}

int DoorsLocked(lua_State *L) {
  lua_pushboolean(L, Doors(L, Self(L)).locked);
  return 1;
}
int SetDoorsLocked(lua_State *L) {
  CThing *building = Self(L);
  const bool locked = Boolean(L, 2, "doors_locked");
  if (Doors(L, building).reason != DoorLockRule::can)
    Fail(L, "unavailable", "api_doors_game", "the game keeps these doors itself");
  Guarded(L, "doors_locked", [&] { DoorLocks::Set(building, locked); });
  return 0;
}
int ReleaseDoors(lua_State *L) {
  CThing *building = Self(L);
  Guarded(L, "release_doors", [&] { DoorLocks::Release(building); });
  return 0;
}

} // namespace

void RegisterThings() {
  Bind("thing_play_sound", {nullptr, nullptr, PlaySound});
  Bind("sound_name", {SoundName});
  Bind("sound_looped", {SoundLooped});
  Bind("sound_stop", {nullptr, nullptr, StopSound});
  Bind("thing_bring", {nullptr, nullptr, Bring});
  Bind("thing_teleport_hero", {nullptr, nullptr, TeleportHero});
  Bind("creature_dead", {Dead});
  Bind("creature_enemy", {Enemy, SetEnemy});
  Bind("creature_ally", {Ally});
  Bind("creature_replace", {nullptr, nullptr, Replace});
  Bind("building_house", {IsHouse});
  Bind("building_shop", {IsShop});
  Bind("building_occupied", {Occupied});
  Bind("building_owned", {Owned});
  Bind("building_own", {nullptr, nullptr, Own});
  Bind("building_rent", {nullptr, nullptr, Rent});
  Bind("building_evict", {nullptr, nullptr, Evict});
  Bind("building_doors_locked", {DoorsLocked, SetDoorsLocked});
  Bind("building_release_doors", {nullptr, nullptr, ReleaseDoors});
  Bind("thing_health", {Health, SetHealth});
  Bind("thing_max_health", {MaxHealth, SetMaxHealth});
  Bind("thing_pos", {Pos, SetPos});
  Bind("thing_definition", {Definition});
  Bind("thing_name", {Name});
  Bind("thing_valid", {Valid});
  Bind("thing_map_mark", {Mark, SetMark});
  Bind("creature_speed", {Speed, SetSpeed});
  Bind("creature_killable", {Killable, SetKillable});
  Bind("creature_kill", {nullptr, nullptr, Kill});
  Bind("creature_opinion", {nullptr, nullptr, Opinion});
  Bind("creature_post_deed", {nullptr, nullptr, PostDeed});
  Bind("attitude_id", {AttitudeId});
  Bind("attitude_name", {AttitudeName});
}

} // namespace Api
