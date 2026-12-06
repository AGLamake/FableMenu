#include "GameFlow.h"

#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <atomic>

namespace GameFlow {
namespace {

// hostile creatures closer than this keep the hero "in combat"
constexpr float enemyRadius = 25.0f;
constexpr int checkInterval = 15;

std::atomic<int> pending{0};
std::atomic<int> saveBlock{static_cast<int>(SaveBlock::Loading)};
std::atomic<int> lastSaveResult{-1};
std::atomic<int> lastSaveBlock{static_cast<int>(SaveBlock::None)};
std::atomic<int> openedBeds{-1};
std::atomic<int> totalBeds{0};
std::atomic<bool> skipCutscenes{false};

constexpr int maxSaveWatchers = 4;
void (*saveWatchers[maxSaveWatchers])() = {};
using SaveStateFn = bool(__thiscall *)(CWorld *, const void *, bool);
SaveStateFn originalSaveState = nullptr;

// CWorld::SaveGameStateInternal: manual saves go through SaveHeroStateInternal
// and autosaves through AutoSaveInternal, both end up here
bool __fastcall SaveState(CWorld *world, void *, const void *name, bool flag) {
  for (auto watcher : saveWatchers) {
    if (watcher)
      watcher();
  }
  return originalSaveState(world, name, flag);
}

bool InstallSaveHook() {
  static bool failed = false;
  if (originalSaveState)
    return true;
  if (failed)
    return false;
  auto *entry = reinterpret_cast<void *>(0x49F4C0);
  failed = !Memory::MemEquals(0x49F4C0, {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x81, 0xec, 0xcc, 0, 0, 0}) ||
           MH_CreateHook(entry, reinterpret_cast<void *>(&SaveState),
                         reinterpret_cast<void **>(&originalSaveState)) != MH_OK;
  if (!failed && MH_EnableHook(entry) != MH_OK) {
    MH_RemoveHook(entry);
    originalSaveState = nullptr;
    failed = true;
  }
  if (failed)
    LogWarning("Save code does not match this Fable.exe");
  return !failed;
}

CThing *Hero() {
  CPlayerManager *players = CMainGameComponent::Get()->GetPlayerManager();
  CPlayer *plr = players ? players->GetMainPlayer() : nullptr;
  return plr ? plr->GetCharacterThing() : nullptr;
}

bool IsActiveThing(const CThing *thing) {
  const unsigned char flags = reinterpret_cast<const unsigned char *>(thing)[0x91];
  return (flags & 4) && (flags & 8) && !(flags & 1) && !(flags & 0x20);
}

bool EnemiesNearby(CThing *hero) {
  const CVector heroPos = *hero->GetPosition();
  for (CThing *creature : GetRegionThings(1)) {
    if (creature == hero || !IsActiveThing(creature) || IsDeadOrBody(creature) ||
        !creature->HasTC(TCI_ENEMY))
      continue;
    const CVector *pos = creature->GetPosition();
    const float dx = pos->X - heroPos.X, dy = pos->Y - heroPos.Y, dz = pos->Z - heroPos.Z;
    if (dx * dx + dy * dy + dz * dz > enemyRadius * enemyRadius)
      continue;
    auto *enemy = reinterpret_cast<CTCEnemy *>(creature->GetTC(TCI_ENEMY));
    if (enemy && enemy->IsEnemyOf(hero))
      return true;
  }
  return false;
}

SaveBlock CheckSave(CWorld *wrld) {
  CGameScriptInterface *script = wrld->GetScriptInterface();
  CThing *hero = Hero();
  if (!script || !hero || !hero->isThingAlive())
    return SaveBlock::NoHero;
  // with this switch the game writes into the player's current slot instead
  if (*(bool *)0x1375741)
    return SaveBlock::OtherSaveMode;
  if (!script->IsSavingEnabled())
    return SaveBlock::Disabled;
  if (script->IsInCutscene() || script->IsCameraInScriptedMode())
    return SaveBlock::Cutscene;
  if (EnemiesNearby(hero))
    return SaveBlock::Enemies;
  return SaveBlock::None;
}

void Save(CWorld *wrld, bool checkPoint) {
  const SaveBlock block = CheckSave(wrld);
  lastSaveBlock.store(static_cast<int>(block));
  if (block != SaveBlock::None) {
    lastSaveResult.store(0);
    return;
  }
  const bool saved = checkPoint ? wrld->AutoSaveCheckPoint() : wrld->AutoSave(false);
  lastSaveResult.store(saved ? 1 : 0);
  LogInfo("%s %s", checkPoint ? "Checkpoint" : "AutoSave", saved ? "written" : "failed");
}

void OpenBeds(CWorld *wrld) {
  CThingSearchTools *search = wrld->GetThingSearchTools();
  auto *list = search ? reinterpret_cast<FableList *>(search->PeekClassList()) : nullptr;
  if (!list || !list->head)
    return;

  int opened = 0, total = 0;
  FableList::Node *head = list->head;
  FableList::Node *node = head->next;
  for (int count = 0; node && node != head && count < 100000; ++count, node = node->next) {
    CThing *thing = node->value;
    if (!thing || !IsActiveThing(thing) || !thing->HasTC(TCI_BED))
      continue;
    auto *bed = reinterpret_cast<CTCBed *>(thing->GetTC(TCI_BED));
    if (!bed)
      continue;
    ++total;
    if (!bed->m_bAvailable) {
      bed->m_bAvailable = true;
      ++opened;
    }
  }
  totalBeds.store(total);
  openedBeds.store(opened);
  LogInfo("Beds: %d opened, %d total", opened, total);
}

} // namespace

bool Request(Action action) {
  int expected = 0;
  return pending.compare_exchange_strong(expected, static_cast<int>(action));
}

bool Busy() { return pending.load() != 0; }
SaveBlock SaveBlocked() { return static_cast<SaveBlock>(saveBlock.load()); }
int LastSaveResult() { return lastSaveResult.load(); }
SaveBlock LastSaveBlock() { return static_cast<SaveBlock>(lastSaveBlock.load()); }
int OpenedBeds() { return openedBeds.load(); }
int TotalBeds() { return totalBeds.load(); }
bool SkipCutscenes() { return skipCutscenes.load(); }

bool WatchSaves(void (*beforeSave)()) {
  if (!InstallSaveHook())
    return false;
  for (auto &watcher : saveWatchers) {
    if (watcher == beforeSave)
      return true;
  }
  for (auto &watcher : saveWatchers) {
    if (!watcher) {
      watcher = beforeSave;
      return true;
    }
  }
  return false;
}
void SetSkipCutscenes(bool skip) { skipCutscenes.store(skip); }

void Update(CWorld *wrld) {
  static int frame = 0;
  if (!wrld || wrld->isLoadRegion() || wrld->isLoadSave()) {
    saveBlock.store(static_cast<int>(SaveBlock::Loading));
    if (!wrld || wrld->isLoadSave())
      openedBeds.store(-1);
    pending.store(0);
    frame = 0;
    return;
  }

  CGameScriptInterface *script = wrld->GetScriptInterface();
  if (skipCutscenes.load() && script && script->IsInCutscene())
    script->SetCutsceneSkippable(true);

  const Action action = static_cast<Action>(pending.load());
  if (action != Action::None) {
    switch (action) {
    case Action::Save: Save(wrld, false); break;
    case Action::CheckPoint: Save(wrld, true); break;
    case Action::OpenBeds: OpenBeds(wrld); break;
    default: break;
    }
    pending.store(0);
    frame = 0;
  }

  if (frame++ % checkInterval == 0)
    saveBlock.store(static_cast<int>(CheckSave(wrld)));
}

} // namespace GameFlow
