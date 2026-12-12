#include "LuaThing.h"
#include "LuaObject.h"
#include "../../core.h"
#include "../../fable/GameAccess.h"
#include "../../fable/Pointer.h"
#include "../../fable/ThingSearchTools.h"
#include "../GiveAllItems.h"
#include "../../gui/log.h"
#include "../GameTime.h"
#include "../HeroProgress.h"
#include "../ThingTransform.h"
#include "../menu/MenuCommon.h"
#include <cstring>

namespace LuaThing {

namespace {

const char *const thingType = "fm.thing";
const char *const worldType = "fm.world";

struct Handle {
  // null for the hero, who is looked up every time
  CIntelligentPointer *thing;
  unsigned generation;
};

unsigned generation = 1;

struct Texts {
  std::string gone = "this object is gone";
  std::string noHero = "there is no hero now";
  std::string noWorld = "there is no world now";
  std::string cantMove = "can't move there: the map is not loaded";
  std::string positive = "'%s' has to be above zero";
  std::string noStats = "the hero has no such value now";
  std::string badDef = "no object or creature '%s'";
  std::string cantGive = "'%s' can't be put into the inventory";
} texts;

int Error(lua_State *L, const std::string &text) { return luaL_error(L, "%s", text.c_str()); }

// what the handle stands for, null if it is gone
CThing *Resolve(const Handle &handle) {
  if (!handle.thing)
    return Game::Hero();
  return handle.generation == generation ? **handle.thing : nullptr;
}

CThing *Self(lua_State *L) { return Check(L, 1); }

CWorld *CheckWorld(lua_State *L) {
  CWorld *world = Game::World();
  if (!world)
    Error(L, texts.noWorld);
  return world;
}

bool IsHero(lua_State *L) { return !static_cast<Handle *>(luaL_checkudata(L, 1, thingType))->thing; }

CTCHeroStats *Stats(lua_State *L) {
  if (!IsHero(L))
    Error(L, texts.noStats);
  CTCHeroStats *stats = (CTCHeroStats *)Self(L)->GetTC(TCI_HERO_STATS);
  if (!stats)
    Error(L, texts.noStats);
  return stats;
}

CTCHaste *Haste(lua_State *L) {
  CTCHaste *haste = (CTCHaste *)Self(L)->GetTC(TCI_HASTE);
  if (!haste)
    Error(L, texts.noStats);
  return haste;
}

int Error(lua_State *L, const std::string &format, const char *name) {
  char text[256];
  snprintf(text, sizeof(text), format.c_str(), name);
  return luaL_error(L, "%s", text);
}

float CheckPositive(lua_State *L, const char *name) {
  const float value = static_cast<float>(LuaObject::CheckNumber(L, name));
  if (value <= 0) {
    char text[256];
    snprintf(text, sizeof(text), texts.positive.c_str(), name);
    Error(L, text);
  }
  return value;
}

std::string DefName(CThing *thing) {
  if (!thing->HasDefinition())
    return "";
  const CDefString def = thing->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, def.tablePos);
  const char *name = buffer.GetStringData();
  return name ? name : "";
}

int GetHealth(lua_State *L) {
  lua_pushnumber(L, Self(L)->m_fHealth);
  return 1;
}
int SetHealth(lua_State *L) {
  Self(L)->m_fHealth = static_cast<float>(LuaObject::CheckNumber(L, "health"));
  return 0;
}
int GetMaxHealth(lua_State *L) {
  lua_pushnumber(L, Self(L)->m_fMaxHealth);
  return 1;
}
int SetMaxHealth(lua_State *L) {
  Self(L)->m_fMaxHealth = static_cast<float>(LuaObject::CheckNumber(L, "max_health"));
  return 0;
}

int GetPos(lua_State *L) {
  const CVector *position = Self(L)->GetPosition();
  if (!position)
    lua_pushnil(L);
  else
    LuaObject::PushVector(L, position->X, position->Y, position->Z);
  return 1;
}
int SetPos(lua_State *L) {
  CThing *thing = Self(L);
  float value[3];
  LuaObject::CheckVector(L, "pos", value);
  CVector position;
  position.X = value[0];
  position.Y = value[1];
  position.Z = value[2];
  if (!ThingTransform::MoveTo(thing, position))
    Error(L, texts.cantMove);
  return 0;
}

int GetDef(lua_State *L) {
  lua_pushstring(L, DefName(Self(L)).c_str());
  return 1;
}
int GetValid(lua_State *L) {
  lua_pushboolean(L, Resolve(*static_cast<Handle *>(luaL_checkudata(L, 1, thingType))) != nullptr);
  return 1;
}

int GetWill(lua_State *L) {
  lua_pushinteger(L, Stats(L)->m_nStamina);
  return 1;
}
int SetWill(lua_State *L) {
  Stats(L)->m_nStamina = LuaObject::CheckInt(L, "will");
  return 0;
}
int GetMaxWill(lua_State *L) {
  lua_pushinteger(L, Stats(L)->m_nMaxStamina);
  return 1;
}
int SetMaxWill(lua_State *L) {
  Stats(L)->m_nMaxStamina = LuaObject::CheckInt(L, "max_will");
  return 0;
}
int GetGold(lua_State *L) {
  lua_pushinteger(L, Stats(L)->m_nMoney);
  return 1;
}
int SetGold(lua_State *L) {
  Stats(L)->m_nMoney = LuaObject::CheckInt(L, "gold");
  return 0;
}

CGameScriptInterface *Script(lua_State *L) { return CheckWorld(L)->GetScriptInterface(); }

// age, morality and renown go through the game, as from the Hero tab
int GetAge(lua_State *L) {
  lua_pushnumber(L, Stats(L)->m_fAge);
  return 1;
}
int SetAge(lua_State *L) {
  CTCHeroStats *stats = Stats(L);
  const float age = CheckPositive(L, "age");
  if (!HeroProgress::ApplyAge(Self(L), Script(L), age))
    stats->m_fAge = age;
  return 0;
}
int GetMorality(lua_State *L) {
  lua_pushinteger(L, Stats(L)->m_nMorality);
  return 1;
}
int SetMorality(lua_State *L) {
  CTCHeroStats *stats = Stats(L);
  const int morality = LuaObject::CheckInt(L, "morality");
  if (!HeroProgress::ApplyMorality(Self(L), Script(L), morality))
    stats->m_nMorality = morality;
  return 0;
}
int GetRenown(lua_State *L) {
  lua_pushinteger(L, Stats(L)->m_nRenownTotal);
  return 1;
}
int SetRenown(lua_State *L) {
  CTCHeroStats *stats = Stats(L);
  const int renown = LuaObject::CheckInt(L, "renown");
  if (!HeroProgress::ApplyRenown(Self(L), Script(L), renown - stats->m_nRenownTotal))
    stats->m_nRenownTotal = renown;
  return 0;
}

int GetSpeed(lua_State *L) {
  lua_pushnumber(L, Haste(L)->GetActionSpeedMultiplier());
  return 1;
}
int SetSpeed(lua_State *L) {
  CTCHaste *haste = Haste(L);
  const float speed = CheckPositive(L, "speed");
  CThing *thing = Self(L);
  haste->UnsetActionSpeedMultiplier(thing);
  haste->SetActionSpeedMultiplier(thing, speed);
  return 0;
}

// hero.give(def [, count]), returns how many went into the inventory
int Give(lua_State *L) {
  const char *name = luaL_checkstring(L, 1);
  const lua_Integer count = luaL_optinteger(L, 2, 1);
  CThing *hero = Game::Hero();
  if (!hero)
    Error(L, texts.noHero);
  if (!object_original_to_id.count(name))
    Error(L, texts.badDef, name);
  const int added = GiveItemByName(hero, name, static_cast<int>(count < 1 ? 1 : count > 100 ? 100 : count));
  if (added < 0)
    Error(L, texts.cantGive, name);
  lua_pushinteger(L, added);
  return 1;
}

int GetGive(lua_State *L) {
  if (!IsHero(L))
    Error(L, texts.noStats);
  lua_pushcfunction(L, Give);
  return 1;
}

const LuaObject::Property thingProperties[] = {{"health", GetHealth, SetHealth},
                                               {"max_health", GetMaxHealth, SetMaxHealth},
                                               {"pos", GetPos, SetPos},
                                               {"speed", GetSpeed, SetSpeed},
                                               {"def", GetDef, nullptr},
                                               {"valid", GetValid, nullptr},
                                               // the hero only
                                               {"will", GetWill, SetWill},
                                               {"max_will", GetMaxWill, SetMaxWill},
                                               {"gold", GetGold, SetGold},
                                               {"age", GetAge, SetAge},
                                               {"morality", GetMorality, SetMorality},
                                               {"renown", GetRenown, SetRenown},
                                               {"give", GetGive, nullptr},
                                               {nullptr, nullptr, nullptr}};

int ThingToString(lua_State *L) {
  const Handle &handle = *static_cast<Handle *>(luaL_checkudata(L, 1, thingType));
  CThing *thing = Resolve(handle);
  const std::string name = !handle.thing ? "hero" : "thing " + (thing ? DefName(thing) : std::string("(gone)"));
  lua_pushstring(L, name.c_str());
  return 1;
}

int ThingEquals(lua_State *L) {
  const Handle *first = static_cast<Handle *>(luaL_testudata(L, 1, thingType));
  const Handle *second = static_cast<Handle *>(luaL_testudata(L, 2, thingType));
  CThing *thing = first ? Resolve(*first) : nullptr;
  lua_pushboolean(L, thing && second && thing == Resolve(*second));
  return 1;
}

int ThingCollect(lua_State *L) {
  delete static_cast<Handle *>(lua_touserdata(L, 1))->thing;
  return 0;
}

void PushHandle(lua_State *L, CThing *thing) {
  Handle *handle = static_cast<Handle *>(lua_newuserdatauv(L, sizeof(Handle), 0));
  *handle = {nullptr, generation};
  luaL_setmetatable(L, thingType);
  if (thing)
    handle->thing = new CIntelligentPointer(thing);
}

// the game keeps the day as 0..1, null without a world
float *DayTime() {
  CWorld *world = Game::World();
  char *time = world ? *reinterpret_cast<char **>(reinterpret_cast<char *>(world) + 28) : nullptr;
  return time ? reinterpret_cast<float *>(time + 8) : nullptr;
}

float &CheckDayTime(lua_State *L) {
  float *time = DayTime();
  if (!time)
    Error(L, texts.noWorld);
  return *time;
}

int GetTime(lua_State *L) {
  lua_pushnumber(L, CheckDayTime(L) * 24.0);
  return 1;
}
int SetTime(lua_State *L) {
  float &time = CheckDayTime(L);
  const double hours = fmod(LuaObject::CheckNumber(L, "time"), 24.0);
  time = static_cast<float>((hours < 0 ? hours + 24.0 : hours) / 24.0);
  return 0;
}

// CGameScriptInterface::GetRegionName in the Steam Fable.exe
bool RegionNameMatches() {
  static const unsigned char code[] = {0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0x8b, 0x01, 0xff, 0x50, 0x34};
  return memcmp(reinterpret_cast<const void *>(0x88E340), code, sizeof(code)) == 0;
}

int GetRegion(lua_State *L) {
  CheckWorld(L);
  lua_pushstring(L, RegionName().c_str());
  return 1;
}

int GetHero(lua_State *L) {
  lua_getglobal(L, "hero");
  return 1;
}

int Find(lua_State *L) {
  const char *name = luaL_checkstring(L, 1);
  CThingSearchTools *search = CheckWorld(L)->GetThingSearchTools();
  lua_newtable(L);
  lua_Integer count = 0;
  ForEachInList(search ? search->PeekClassList() : nullptr, 100000, [&](CThing *thing) {
    if (_stricmp(DefName(thing).c_str(), name) == 0) {
      PushHandle(L, thing);
      lua_rawseti(L, -2, ++count);
    }
    return true;
  });
  return 1;
}

int GetFind(lua_State *L) {
  lua_pushcfunction(L, Find);
  return 1;
}

// the definitions the menu itself can make
bool IsCreature(const char *name) {
  for (const auto &entry : crt_dir) {
    if (entry.second.original == name)
      return true;
  }
  return false;
}

// world.spawn(def, pos), returns what was made
int Spawn(lua_State *L) {
  const char *name = luaL_checkstring(L, 1);
  float value[3];
  LuaObject::ReadVector(L, 2, "pos", value);
  CheckWorld(L);
  const bool creature = IsCreature(name);
  if (!creature && !object_original_to_id.count(name))
    Error(L, texts.badDef, name);
  const int id = DefIndex(name);
  if (id <= 0)
    Error(L, texts.badDef, name);
  CVector position;
  position.X = value[0];
  position.Y = value[1];
  position.Z = value[2];
  Push(L, creature ? CreateCreature(id, &position, 0) : CreateThing(id, &position, 0, 0, 0, (char *)"obj"));
  return 1;
}

int GetSpawn(lua_State *L) {
  lua_pushcfunction(L, Spawn);
  return 1;
}

const LuaObject::Property worldProperties[] = {{"time", GetTime, SetTime},
                                               {"region", GetRegion, nullptr},
                                               {"hero", GetHero, nullptr},
                                               {"find", GetFind, nullptr},
                                               {"spawn", GetSpawn, nullptr},
                                               {nullptr, nullptr, nullptr}};

void ReadTexts() {
  LuaObject::Messages messages;
  messages.noProperty = GetLang().ReadString("Console", "con_no_property", "no property '%s'");
  messages.readOnly = GetLang().ReadString("Console", "con_read_only", "'%s' can't be changed");
  messages.needNumber = GetLang().ReadString("Console", "con_need_number", "'%s' needs a number");
  messages.needVector = GetLang().ReadString("Console", "con_need_vector", "'%s' needs {x, y, z}");
  LuaObject::SetMessages(messages);
  texts.gone = GetLang().ReadString("Console", "con_thing_gone", "this object is gone");
  texts.noHero = GetLang().ReadString("Console", "con_no_hero", "there is no hero now");
  texts.noWorld = GetLang().ReadString("Console", "con_no_world", "there is no world now");
  texts.cantMove = GetLang().ReadString("Console", "con_cant_move", "can't move there: the map is not loaded");
  texts.positive = GetLang().ReadString("Console", "con_positive", "'%s' has to be above zero");
  texts.noStats = GetLang().ReadString("Console", "con_no_stats", "the hero has no such value now");
  texts.badDef = GetLang().ReadString("Console", "con_bad_def", "no object or creature '%s'");
  texts.cantGive = GetLang().ReadString("Console", "con_cant_give", "'%s' can't be put into the inventory");
}

} // namespace

void Install(lua_State *L) {
  ReadTexts();
  LuaObject::NewType(L, thingType, thingProperties, ThingToString, ThingEquals, ThingCollect);
  LuaObject::NewType(L, worldType, worldProperties, nullptr, nullptr, nullptr);
  PushHandle(L, nullptr);
  lua_setglobal(L, "hero");
  lua_newuserdatauv(L, 1, 0);
  luaL_setmetatable(L, worldType);
  lua_setglobal(L, "world");
}

std::string RegionName() {
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  if (!script || !RegionNameMatches())
    return "";
  CCharString *region = CallMethodAndReturn<CCharString *, 0x88E340, CGameScriptInterface *>(script);
  const char *name = region ? region->GetStringData() : nullptr;
  return name ? name : "";
}

int Hour() {
  const float *time = DayTime();
  return time && *time >= 0.0f && *time <= 1.0f ? static_cast<int>(*time * 24.0f) % 24 : -1;
}

void NewWorld() { generation++; }

LuaTasks::Use Describe(CThing *thing) {
  LuaTasks::Use use;
  use.def = DefName(thing);
  if (const CVector *position = thing->GetPosition()) {
    use.x = position->X;
    use.y = position->Y;
    use.z = position->Z;
  }
  use.region = RegionName();
  return use;
}

void Push(lua_State *L, CThing *thing) {
  if (thing)
    PushHandle(L, thing);
  else
    lua_pushnil(L);
}

CThing *Check(lua_State *L, int idx) {
  const Handle &handle = *static_cast<Handle *>(luaL_checkudata(L, idx, thingType));
  CThing *thing = Resolve(handle);
  if (!thing)
    Error(L, handle.thing ? texts.gone : texts.noHero);
  return thing;
}

} // namespace LuaThing
