#include "LuaEvents.h"
#include "LuaDeath.h"
#include "LuaHit.h"
#include "LuaPickup.h"
#include "LuaXp.h"
#include "LuaThing.h"
#include "LuaWatch.h"
#include "LuaSandbox.h"
#include "api/ApiObjects.h"
#include "../../fable/GameAccess.h"
#include "../../fable/QuestManager.h"
#include "../GameFlow.h"
#include "../menu/MenuCommon.h"

namespace LuaEvents {

namespace {

// quests and enemies are looked through less often than every frame
const float slowStep = 0.5f;

LuaWatch::Text region;
LuaWatch::Value hour;
LuaWatch::Value death;
LuaWatch::Value combat;
LuaWatch::Quests quests;
float slowAge = slowStep;

// fields of e, the unused ones stay out
struct Info {
  const char *names[3];
  const char *texts[3];
  const char *quest;
  const char *flag;
  bool flagValue;
  const char *number;
  int numberValue;
};

// e, under lua_pcall: making the objects can run out of memory
int MakeEvent(lua_State *L) {
  const Info &info = *static_cast<const Info *>(lua_touserdata(L, 1));
  lua_createtable(L, 0, 3);
  for (int i = 0; i < 3 && info.names[i]; i++) {
    lua_pushstring(L, info.texts[i]);
    lua_setfield(L, -2, info.names[i]);
  }
  // a quest the menu does not list has only its id
  if (info.quest && Api::PushItemById(L, "quests", info.quest))
    lua_setfield(L, -2, "quest");
  if (info.flag) {
    lua_pushboolean(L, info.flagValue);
    lua_setfield(L, -2, info.flag);
  }
  if (info.number) {
    lua_pushinteger(L, info.numberValue);
    lua_setfield(L, -2, info.number);
  }
  return 1;
}

void Emit(lua_State *L, LuaTasks::Scheduler &scheduler, const char *event, Info info = Info()) {
  const int top = lua_gettop(L);
  if (!lua_checkstack(L, 8))
    return;
  lua_pushcfunction(L, MakeEvent);
  lua_pushlightuserdata(L, &info);
  if (LuaSandbox::Call(L, 1, 1))
    scheduler.Emit(event, 1);
  lua_settop(L, top);
}

bool QuestCompleted(const std::string &name) {
  CQuestManager *manager = CQuestManager::Get();
  CCharString script(const_cast<char *>(name.c_str()));
  return manager && manager->IsQuestCompleted(&script);
}

void LookAtQuests(lua_State *L, LuaTasks::Scheduler &scheduler) {
  CQuestManager *manager = CQuestManager::Get();
  std::vector<std::string> active;
  if (!manager || !manager->GetActiveQuestNames(active))
    return;
  for (const LuaWatch::Change &change : quests.Look(active, QuestCompleted))
    Emit(L, scheduler, "quest",
         {{"id", "status", "previous"}, {change.name.c_str(), change.status, change.old}, change.name.c_str()});
}

void LookAtCombat(lua_State *L, LuaTasks::Scheduler &scheduler) {
  CThing *hero = Game::Hero();
  if (!hero || !hero->GetPosition())
    return;
  const bool fighting = GameFlow::EnemiesNearby(hero);
  if (combat.Look(fighting)) {
    Info info = {};
    info.flag = "fighting";
    info.flagValue = fighting;
    Emit(L, scheduler, "combat", info);
  }
}

} // namespace

void Update(lua_State *L, LuaTasks::Scheduler &scheduler, float seconds) {
  if (scheduler.Has("region")) {
    const std::string now = LuaThing::RegionName();
    std::string old;
    if (!now.empty() && region.Look(now, &old))
      Emit(L, scheduler, "region", {{"region", "previous"}, {now.c_str(), old.c_str()}});
  } else {
    region.Forget();
  }

  if (scheduler.Has("hour")) {
    const int now = LuaThing::Hour();
    if (now >= 0 && hour.Look(now)) {
      Info info = {};
      info.number = "hour";
      info.numberValue = now;
      Emit(L, scheduler, "hour", info);
    }
  } else {
    hour.Forget();
  }

  if (scheduler.Has("hero_death")) {
    if (CThing *hero = Game::Hero()) {
      const bool dead = hero->m_fHealth <= 0.0f;
      if (death.Look(dead) && dead)
        Emit(L, scheduler, "hero_death");
    }
  } else {
    death.Forget();
  }

  // the hook of the last handler is taken off
  if (!scheduler.Has("hit"))
    LuaHit::Disable();
  if (!scheduler.Has("death"))
    LuaDeath::Disable();
  if (!scheduler.Has("pickup"))
    LuaPickup::Disable();
  if (!scheduler.Has("xp"))
    LuaXp::Disable();

  slowAge += seconds;
  const bool slow = slowAge >= slowStep;
  if (slow)
    slowAge = 0;
  if (!scheduler.Has("quest"))
    quests.Forget();
  else if (slow)
    LookAtQuests(L, scheduler);
  if (!scheduler.Has("combat"))
    combat.Forget();
  else if (slow)
    LookAtCombat(L, scheduler);
}

void Forget() {
  region.Forget();
  hour.Forget();
  death.Forget();
  combat.Forget();
  quests.Forget();
  slowAge = slowStep;
}

} // namespace LuaEvents
