#include "LuaHit.h"
#include "LuaThing.h"
#include "../../core.h"
#include "../../fable/GameAccess.h"
#include "../hooks/HitDamage.h"
#include "../hooks/HitHook.h"
#include "../menu/MenuCommon.h"
#include <cmath>

namespace LuaHit {

namespace {

// offsets in CHitParameters
const int damageMap = 0x30;
const int thingHitting = 0x50;
// the game's own way to leave a hit without effect
const int hitNegated = 0x27;

lua_State *state = nullptr;
LuaTasks::Scheduler *tasks = nullptr;
DWORD gameThread = 0;
bool busy = false;

struct Info {
  CThing *attacker;
  CThing *target;
  float damage;
};

// e, under lua_pcall: making the objects can run out of memory
int MakeEvent(lua_State *L) {
  const Info &info = *static_cast<const Info *>(lua_touserdata(L, 1));
  lua_createtable(L, 0, 4);
  LuaThing::Push(L, info.attacker);
  lua_setfield(L, -2, "attacker");
  LuaThing::Push(L, info.target);
  lua_setfield(L, -2, "target");
  lua_pushnumber(L, info.damage);
  lua_setfield(L, -2, "damage");
  lua_pushboolean(L, 0);
  lua_setfield(L, -2, "cancel");
  return 1;
}

// what the handlers left in e, without its metamethods
void ReadEvent(lua_State *L, float &damage, bool &cancel) {
  lua_pushliteral(L, "damage");
  if (lua_rawget(L, -2) == LUA_TNUMBER) {
    const double value = lua_tonumber(L, -1);
    if (std::isfinite(value) && value >= 0 && value <= 1e9)
      damage = static_cast<float>(value);
  }
  lua_pop(L, 1);
  lua_pushliteral(L, "cancel");
  lua_rawget(L, -2);
  cancel = lua_toboolean(L, -1) != 0;
  lua_pop(L, 1);
}

// false if the hit stays as it was
bool Ask(Info &info, bool &cancel) {
  const int top = lua_gettop(state);
  if (!lua_checkstack(state, 8))
    return false;
  lua_pushcfunction(state, MakeEvent);
  lua_pushlightuserdata(state, &info);
  if (!LuaSandbox::Call(state, 1, 1))
    return false;
  lua_pushvalue(state, -1);
  // one handler failing leaves the hit to the game
  const bool done = tasks->Emit("hit", 1);
  if (done)
    ReadEvent(state, info.damage, cancel);
  lua_settop(state, top);
  return done;
}

void OnHit(HitHook::Hit &hit) {
  CWorld *world = Game::World();
  if (!state || busy || GetCurrentThreadId() != gameThread || !hit.victim || !hit.params || !world ||
      world->isLoadSave() || !tasks->Has("hit")) {
    hit.Pass();
    return;
  }
  std::vector<float *> values;
  HitDamage::Values(*reinterpret_cast<HitDamage::Node **>(hit.params + damageMap), values);
  Info info;
  info.attacker = CallMethodAndReturn<CThing *, 0xA01B50, unsigned char *>(hit.params + thingHitting);
  info.target = hit.victim;
  info.damage = HitDamage::Total(values);
  const float damage = info.damage;
  bool cancel = false;

  busy = true;
  const bool answered = Ask(info, cancel);
  busy = false;

  if (!answered || (!cancel && info.damage == damage)) {
    hit.Pass();
    return;
  }
  // the same parameters may go on to another creature, so they are put back
  std::vector<float> saved;
  for (const float *value : values)
    saved.push_back(*value);
  const unsigned char negated = hit.params[hitNegated];
  HitDamage::SetTotal(values, cancel ? 0 : info.damage);
  if (cancel)
    hit.params[hitNegated] = 1;
  hit.Pass();
  for (size_t i = 0; i < values.size(); i++)
    *values[i] = saved[i];
  hit.params[hitNegated] = negated;
}

} // namespace

bool Enable(lua_State *L, LuaTasks::Scheduler &scheduler) {
  state = L;
  tasks = &scheduler;
  gameThread = GetCurrentThreadId();
  return HitHook::Add(OnHit);
}

void Disable() {
  if (!state)
    return;
  HitHook::Remove(OnHit);
  state = nullptr;
  tasks = nullptr;
}

void SetBusy(bool value) { busy = value; }

} // namespace LuaHit
