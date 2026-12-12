#include "LuaEvents.h"
#include "LuaDeath.h"
#include "LuaHit.h"
#include "LuaPickup.h"
#include "LuaXp.h"
#include "LuaThing.h"
#include "LuaWatch.h"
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

void Emit(lua_State *L, LuaTasks::Scheduler &scheduler, const char *event, const char *first,
          const char *second = nullptr, const char *third = nullptr) {
  int count = 0;
  for (const char *text : {first, second, third}) {
    if (text) {
      lua_pushstring(L, text);
      count++;
    }
  }
  scheduler.Emit(event, count);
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
    Emit(L, scheduler, "quest", change.name.c_str(), change.status, change.old);
}

void LookAtCombat(lua_State *L, LuaTasks::Scheduler &scheduler) {
  CThing *hero = Game::Hero();
  if (!hero || !hero->GetPosition())
    return;
  const bool fighting = GameFlow::EnemiesNearby(hero);
  if (combat.Look(fighting)) {
    lua_pushboolean(L, fighting);
    scheduler.Emit("combat", 1);
  }
}

} // namespace

void Update(lua_State *L, LuaTasks::Scheduler &scheduler, float seconds) {
  if (scheduler.Has("region")) {
    const std::string now = LuaThing::RegionName();
    std::string old;
    if (!now.empty() && region.Look(now, &old))
      Emit(L, scheduler, "region", now.c_str(), old.c_str());
  } else {
    region.Forget();
  }

  if (scheduler.Has("hour")) {
    const int now = LuaThing::Hour();
    if (now >= 0 && hour.Look(now)) {
      lua_pushinteger(L, now);
      scheduler.Emit("hour", 1);
    }
  } else {
    hour.Forget();
  }

  if (scheduler.Has("hero_death")) {
    if (CThing *hero = Game::Hero()) {
      const bool dead = hero->m_fHealth <= 0.0f;
      if (death.Look(dead) && dead)
        scheduler.Emit("hero_death", 0);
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
