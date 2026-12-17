#include "menu/MenuCommon.h"
#include "ItemLimits.h"
#include "WornHide.h"
#include "Scars.h"
#include "LookGuard.h"
#include "ShieldThorns.h"

std::atomic<bool> hideSheathedWeapons{false};
static std::atomic<CThing *> sheathedItems[2]{};
using DrawIsDrawableFn = bool(__thiscall *)(CThing *);
static DrawIsDrawableFn originalDrawIsDrawable = nullptr;

static bool __fastcall DrawIsDrawableHook(CThing *thing, void *) {
  if (hideSheathedWeapons.load(std::memory_order_relaxed) && thing &&
      (thing == sheathedItems[0].load(std::memory_order_relaxed) ||
       thing == sheathedItems[1].load(std::memory_order_relaxed)))
    return false;
  return originalDrawIsDrawable(thing);
}

static bool InstallSheathedVisibilityHook() {
  if (originalDrawIsDrawable)
    return true;
  void *target = reinterpret_cast<void *>(0x4C7790);
  if (MH_CreateHook(target, reinterpret_cast<void *>(&DrawIsDrawableHook),
                    reinterpret_cast<void **>(&originalDrawIsDrawable)) != MH_OK)
    return false;
  if (MH_EnableHook(target) != MH_OK) {
    MH_RemoveHook(target);
    originalDrawIsDrawable = nullptr;
    return false;
  }
  return true;
}

std::atomic<bool> stopLastGuardTier{false};
using CanBeRecreatedFn = bool(__thiscall *)(void *);
static CanBeRecreatedFn originalCanBeRecreated = nullptr;

static bool IsGuardOnLastTier(void *dummy) {
  __try {
    // the flag makes CTCDummyVillager take its type from the guard respawn list
    if (!*reinterpret_cast<bool *>(reinterpret_cast<char *>(dummy) + 0x49))
      return false;
    CThing *thing = *reinterpret_cast<CThing **>(reinterpret_cast<char *>(dummy) + 4);
    auto *member = (CTCVillageMember *)thing->GetTC(TCI_VILLAGE_MEMBER);
    CTCVillage *village = member ? member->GetPVillage() : nullptr;
    CGuardRespawns respawns;
    if (!village || !village->GetGuardRespawns(&respawns))
      return false;
    return IsLastGuardTier(respawns.quantities, respawns.tiers,
                           village->GetGuardRespawnCount());
  } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

static bool __fastcall CanBeRecreatedHook(void *dummy, void *) {
  bool result = originalCanBeRecreated(dummy);
  if (result && stopLastGuardTier.load(std::memory_order_relaxed) &&
      IsGuardOnLastTier(dummy))
    return false;
  return result;
}

static bool InstallGuardRespawnHook() {
  if (originalCanBeRecreated)
    return true;
  void *target = reinterpret_cast<void *>(0x72F9E0);
  // CTCDummyVillager::CanBeRecreated: reads the "recreate" flag at +0x48
  if (!Memory::MemEquals(0x72F9E0, {0x51, 0x53, 0x8b, 0xd9, 0x8a, 0x43, 0x48, 0x84, 0xc0}))
    return false;
  if (MH_CreateHook(target, reinterpret_cast<void *>(&CanBeRecreatedHook),
                    reinterpret_cast<void **>(&originalCanBeRecreated)) != MH_OK)
    return false;
  if (MH_EnableHook(target) != MH_OK) {
    MH_RemoveHook(target);
    originalCanBeRecreated = nullptr;
    return false;
  }
  return true;
}

bool slotsLimit = false;
bool fishingAnywhere = false;
bool disableRegionBounds = false;
bool creatureDecay = true;

void SetSlotsLimitDisabled(bool disabled) {
  slotsLimit = CodePatches::Set(CodePatches::NoSlotsLimit, disabled) && disabled;
}

void SetLandFishing(bool enabled) {
  fishingAnywhere = CodePatches::Set(CodePatches::LandFishing, enabled) && enabled;
}

void SetRegionBoundsDisabled(bool disabled) {
  disableRegionBounds = CodePatches::Set(CodePatches::NoRegionBounds, disabled) && disabled;
}

void SetCreatureDecay(bool enabled) {
  // the patch keeps the bodies, so it is on while decay is off
  creatureDecay = !(CodePatches::Set(CodePatches::NoCreatureDecay, !enabled) && !enabled);
}

bool keepSummonCreature = false;

void SetKeepSummonCreature(bool keep) {
  // CTCSummonableCreature::OnDie: when the hero's minion kills a weaker creature
  // it calls CTCSummonSpell::SetSummonCreatureGlobalDefNum, which stores that
  // creature in 0x138306C and recreates the minion as it. Skipping the call
  // (its three arguments are already pushed) keeps the minion and the ID.
  keepSummonCreature = CodePatches::Set(CodePatches::KeepSummon, keep) && keep;
}

bool rushNoTarget = false;

void SetRushNoTarget(bool on) {
  rushNoTarget = CodePatches::Set(CodePatches::RushNoTarget, on) && on;
}

void SetHideAutoSave(bool hide) {
  FGlobals::GDoNotCallStartAutoSaveProgress = hide;
  // SaveGameState variable reset
  CodePatches::Set(CodePatches::HideAutoSave, hide);
}

static const char *const rememberedToggleKeys[RT_COUNT] = {
    "bInfiniteHealth",  "bInfiniteWill",       "bHeroGodMode",
    "bHeroJump",        "bHeroSprint",         "bNoSlotsLimit",
    "bLandFishing",     "bNoRegionBounds",     "bCreatureDecay",
    "bNoBodyguardsLimit", "bHideAutoSave",     "bHideSheathed",
    "bStopLastGuardTier", "bMinimap",          "bDisplayHUD",
    "bEnemyGodMode",    "bParticles",          "bQuestRegions",
    "bSkipCutscenes",   "bKeepSummonCreature", "bNoItemLimit",
    "bRushNoTarget",    "bHideWornHead",       "bHideWornTorso",
    "bHideWornHands",   "bHideWornLegs",       "bHideWornFeet",
    "bShieldThorns",    "bNoNewScars",
    "bKeepHair",        "bKeepClothes"};

static std::atomic<int> rememberedToggles[RT_COUNT];
static eToggleApplyGate rememberedTogglesGate;

static bool IsDisplayToggle(int id) {
  return id == RT_MINIMAP || id == RT_DISPLAY_HUD;
}

static void LoadRememberedToggles() {
  CIniReader user((char *)MOD_USER_INI);
  for (int i = 0; i < RT_COUNT; i++) {
    int value = user.ReadInteger((char *)"Toggles",
                                 (char *)rememberedToggleKeys[i],
                                 TOGGLE_NOT_SAVED);
    rememberedToggles[i].store(value == 0 || value == 1 ? value
                                                         : TOGGLE_NOT_SAVED);
  }
}

static void EnsureRememberedTogglesLoaded() {
  static std::atomic<bool> loaded{false};
  if (!loaded.exchange(true))
    LoadRememberedToggles();
}

void RememberToggle(int id, bool value) {
  if (!SettingsMgr->bRememberToggles)
    return;
  EnsureRememberedTogglesLoaded();
  rememberedToggles[id].store(value);
  static CIniReader user((char *)MOD_USER_INI);
  user.WriteInteger((char *)"Toggles", (char *)rememberedToggleKeys[id],
                    value);
}

// The toggles that need the world (minimap, HUD) are only saved on a click.
static bool GetToggle(int id, bool &value) {
  switch (id) {
  case RT_INFINITE_HEALTH: value = GetMenu().m_bGodMode; return true;
  case RT_INFINITE_WILL: value = GetMenu().m_bInfiniteWill; return true;
  case RT_HERO_GOD_MODE: value = NGlobalConsole::HeroGodMode; return true;
  case RT_HERO_JUMP: value = NGlobalConsole::EnableHeroJump; return true;
  case RT_HERO_SPRINT: value = NGlobalConsole::EnableHeroSprint; return true;
  case RT_NO_SLOTS_LIMIT: value = slotsLimit; return true;
  case RT_LAND_FISHING: value = fishingAnywhere; return true;
  case RT_NO_REGION_BOUNDS: value = disableRegionBounds; return true;
  case RT_CREATURE_DECAY: value = creatureDecay; return true;
  case RT_NO_BODYGUARDS_LIMIT: value = GetMenu().m_bNoBodyGuardsLimit; return true;
  case RT_HIDE_AUTOSAVE: value = FGlobals::GDoNotCallStartAutoSaveProgress; return true;
  case RT_HIDE_SHEATHED: value = hideSheathedWeapons.load(); return true;
  case RT_STOP_LAST_GUARD_TIER: value = stopLastGuardTier.load(); return true;
  case RT_ENEMY_GOD_MODE: value = NGlobalConsole::EnemyGodMode; return true;
  case RT_PARTICLES: value = NGlobalConsole::EnableParticles; return true;
  case RT_QUEST_REGIONS: value = NGlobalConsole::GEnableRegionLockingSaveSystem; return true;
  case RT_SKIP_CUTSCENES: value = GameFlow::SkipCutscenes(); return true;
  case RT_KEEP_SUMMON_CREATURE: value = keepSummonCreature; return true;
  case RT_NO_ITEM_LIMIT: value = ItemLimits::Raised(); return true;
  case RT_RUSH_NO_TARGET: value = rushNoTarget; return true;
  case RT_SHIELD_THORNS: value = ShieldThorns::Enabled(); return true;
  case RT_NO_NEW_SCARS: value = Scars::Blocked(); return true;
  case RT_KEEP_HAIR: value = LookGuard::HairKept(); return true;
  case RT_KEEP_CLOTHES: value = LookGuard::ClothesKept(); return true;
  case RT_HIDE_WORN_HEAD: case RT_HIDE_WORN_TORSO: case RT_HIDE_WORN_HANDS:
  case RT_HIDE_WORN_LEGS: case RT_HIDE_WORN_FEET:
    value = WornHide::Hidden(id - RT_HIDE_WORN_HEAD + 1);
    return true;
  }
  return false;
}

// Called when bRememberToggles gets turned on: the current state becomes the saved one.
void RememberCurrentToggles() {
  for (int i = 0; i < RT_COUNT; i++) {
    bool value;
    if (GetToggle(i, value))
      RememberToggle(i, value);
  }
}

void ApplyToggle(int id, bool value, CWorld *wrld) {
  switch (id) {
  case RT_INFINITE_HEALTH: GetMenu().m_bGodMode = value; break;
  case RT_INFINITE_WILL: GetMenu().m_bInfiniteWill = value; break;
  case RT_HERO_GOD_MODE: NGlobalConsole::HeroGodMode = value; break;
  case RT_HERO_JUMP: NGlobalConsole::EnableHeroJump = value; break;
  case RT_HERO_SPRINT: NGlobalConsole::EnableHeroSprint = value; break;
  case RT_NO_SLOTS_LIMIT: SetSlotsLimitDisabled(value); break;
  case RT_LAND_FISHING: SetLandFishing(value); break;
  case RT_NO_REGION_BOUNDS: SetRegionBoundsDisabled(value); break;
  case RT_CREATURE_DECAY: SetCreatureDecay(value); break;
  case RT_NO_BODYGUARDS_LIMIT: GetMenu().m_bNoBodyGuardsLimit = value; break;
  case RT_HIDE_AUTOSAVE: SetHideAutoSave(value); break;
  case RT_HIDE_SHEATHED:
    if (value && !InstallSheathedVisibilityHook()) {
      LogError("Unable to hook sheathed weapon visibility");
      value = false;
    }
    hideSheathedWeapons.store(value);
    break;
  case RT_STOP_LAST_GUARD_TIER:
    if (value && !InstallGuardRespawnHook()) {
      LogError("Unable to hook guard respawn");
      value = false;
    }
    stopLastGuardTier.store(value);
    break;
  case RT_MINIMAP:
    if (bool *minimap = wrld->GetMinimap())
      *minimap = value;
    break;
  case RT_DISPLAY_HUD:
    if (CHUD *hud = GetHud())
      hud->m_bDisplay = value;
    break;
  case RT_ENEMY_GOD_MODE: NGlobalConsole::EnemyGodMode = value; break;
  case RT_PARTICLES: NGlobalConsole::EnableParticles = value; break;
  case RT_QUEST_REGIONS: NGlobalConsole::GEnableRegionLockingSaveSystem = value; break;
  case RT_SKIP_CUTSCENES: GameFlow::SetSkipCutscenes(value); break;
  case RT_KEEP_SUMMON_CREATURE: SetKeepSummonCreature(value); break;
  case RT_NO_ITEM_LIMIT: ItemLimits::Set(value); break;
  case RT_RUSH_NO_TARGET: SetRushNoTarget(value); break;
  case RT_SHIELD_THORNS: ShieldThorns::Set(value); break;
  case RT_NO_NEW_SCARS: Scars::Block(value); break;
  case RT_KEEP_HAIR: LookGuard::KeepHair(value); break;
  case RT_KEEP_CLOTHES: LookGuard::KeepClothes(value); break;
  case RT_HIDE_WORN_HEAD: case RT_HIDE_WORN_TORSO: case RT_HIDE_WORN_HANDS:
  case RT_HIDE_WORN_LEGS: case RT_HIDE_WORN_FEET:
    WornHide::Set(id - RT_HIDE_WORN_HEAD + 1, value);
    break;
  }
}

// Runs on every world update; applies the saved toggles once the world is
// ready and again after each load.
void UpdateRememberedToggles(CWorld *wrld) {
  bool loading = wrld && (wrld->isLoadRegion() || wrld->isLoadSave());
  if (!rememberedTogglesGate.Update(wrld != nullptr, loading) ||
      !SettingsMgr->bRememberToggles)
    return;
  EnsureRememberedTogglesLoaded();
  int applied = 0;
  for (int i = 0; i < RT_COUNT; i++) {
    int saved = rememberedToggles[i].load();
    if (!ShouldApplyToggle(saved, IsDisplayToggle(i)))
      continue;
    ApplyToggle(i, saved == 1, wrld);
    applied++;
  }
  LogDebug("Restored %d remembered toggles", applied);
}

void UpdateSheathedItems(CThing *hero) {
  static bool previousEnabled = false;
  CThing *first = nullptr, *second = nullptr;
  const bool enabled = hideSheathedWeapons.load(std::memory_order_relaxed);
  if (hero && (enabled || previousEnabled)) {
    CTCCarrying *carrying = (CTCCarrying *)hero->GetTC(TCI_CARRYING);
    CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
    if (carrying && defs) {
      static int slots[2] = {-1, -1};
      static bool slotsResolved = false;
      if (!slotsResolved) {
        CCharString primary((char *)"CARRY_SLOT_PRIMARY_SHEATHE");
        CCharString secondary((char *)"CARRY_SLOT_SECONDARY_SHEATHE");
        slots[0] = defs->GetDefGlobalIndexFromName(&primary);
        slots[1] = defs->GetDefGlobalIndexFromName(&secondary);
        slotsResolved = true;
        if (slots[0] < 0 || slots[1] < 0)
          LogError("Unable to resolve sheathed weapon slots");
      }
      if (slots[0] >= 0)
        first = carrying->GetThingInCarrySlot(slots[0]);
      if (slots[1] >= 0)
        second = carrying->GetThingInCarrySlot(slots[1]);
    }
  }
  if (previousEnabled != enabled ||
      (enabled && (first != sheathedItems[0].load(std::memory_order_relaxed) ||
                   second != sheathedItems[1].load(std::memory_order_relaxed)))) {
    for (CThing *thing : {first, second}) {
      if (thing) {
        CTCGraphicAppearance *appearance =
            (CTCGraphicAppearance *)thing->GetTC(TCI_GRAPHIC_APPEARANCE_NEW);
        if (appearance)
          CallMethod<0x4BF9E0, CTCGraphicAppearance *, unsigned int>(appearance, 15);
      }
    }
  }
  sheathedItems[0].store(enabled ? first : nullptr, std::memory_order_relaxed);
  sheathedItems[1].store(enabled ? second : nullptr, std::memory_order_relaxed);
  previousEnabled = enabled;
}
