#include "Menu.h"
#include "../fable/GameAccess.h"
#include "Settings.h"

#include "../helper/eKeyboardMan.h"
#include "../helper/eMouse.h"

#include "../Fable.h"
#include "../utils/MemoryMgr.h"

#include "../gui/gui_impl_dx9.h"
#include "../gui/imgui/imgui.h"
#include "../gui/notifications.h"


#include "FreeCamera.h"

#include <Windows.h>


#include "../fable/Thing.h"
#include "../fable/DeadCreature.h"
#include "GameTime.h"
#include "GuardRespawn.h"
#include "RememberedToggles.h"
#include "BodyModels.h"
#include "CharacterAppearance.h"
#include "HeroTattoos.h"
#include "HeroHands.h"
#include "MapMarks.h"
#include "NpcWeapons.h"
#include "HeroWeapons.h"
#include "HeroAbilities.h"
#include "HeroProgress.h"
#include "ItemModels.h"
#include "GiveAllItems.h"
#include "../core.h"
#include "../minhook/include/MinHook.h"
#include "../gui/log.h"
#include "../utils/CsvReader.h"
#include "../utils/IniReader.h"
#include "../utils/ModPaths.h"
#include "menu/MenuCommon.h"
#include "BuildGhost.h"
#include "Placement.h"
#include "HeroPreview.h"
#include "CodePatches.h"
#include "ThingTransform.h"
#include "WorldActions.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <new>
#include <unordered_map>
#include <string>

using namespace Memory::VP;
std::atomic<bool> hideSheathedWeapons{false};
std::atomic<int> givePotionState{0};
std::atomic<int> givePotionGroups{0};
std::atomic<int> giveItemResults[IM_ARRAYSIZE(giveItems)]{};
std::atomic<bool> giveItemCancel{false};
std::atomic<bool> giveItemDryRun{true};
std::atomic<bool> giveExpandSlots{false};
std::atomic<CThing *> givePotionHero{nullptr};

static const char *giveAbilityNames[] = {
    "OBJECT_ABILITY_FORCE_PUSH_DUMMY",
    "OBJECT_ABILITY_TIME_SPELL_DUMMY",
    "OBJECT_ABILITY_ENFLAME_SPELL_DUMMY",
    "OBJECT_ABILITY_PHYSICAL_SHIELD_SPELL_DUMMY",
    "OBJECT_ABILITY_TURNCOAT_SPELL_DUMMY",
    "OBJECT_ABILITY_DRAIN_LIFE_SPELL_DUMMY",
    "OBJECT_ABILITY_RAISE_DEAD_SPELL_DUMMY",
    "OBJECT_ABILITY_BERSERK_DUMMY",
    "OBJECT_ABILITY_DOUBLE_STRIKE_DUMMY",
    "OBJECT_ABILITY_SUMMON_SPELL_DUMMY",
    "OBJECT_ABILITY_LIGHTNING_SPELL_DUMMY",
    "OBJECT_ABILITY_BATTLE_CHARGE_DUMMY",
    "OBJECT_ABILITY_ASSASSIN_RUSH_DUMMY",
    "OBJECT_ABILITY_HEAL_LIFE_SPELL_DUMMY",
    "OBJECT_ABILITY_GHOST_SWORD_SPELL_DUMMY",
    "OBJECT_ABILITY_FIREBALL_SPELL_DUMMY",
    "OBJECT_ABILITY_MULTI_ARROW_DUMMY",
    "OBJECT_ABILITY_DIVINE_WRATH_SPELL_DUMMY",
    "OBJECT_ABILITY_UNHOLY_POWER_SPELL_DUMMY",
};

bool MatchesGiveGroup(int index, int group) {
  if (group >= giveSuitGroupBase) return IsGiveSuitPart(group - giveSuitGroupBase, giveItems[index].name);
  return group == 25 || giveItems[index].group == group;
}

// A category with no definition holds 0, -1 or a stale pointer where the definition goes, and the game
// counts a reference in it (+4) and reads a flag (+0x4c)
static bool WritableAt(const void *address) {
  MEMORY_BASIC_INFORMATION info;
  if (!VirtualQuery(address, &info, sizeof(info)) || info.State != MEM_COMMIT || (info.Protect & PAGE_GUARD))
    return false;
  return (info.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

static bool UsableDefinition(unsigned char *definition) {
  return reinterpret_cast<uintptr_t>(definition) >= 0x10000 && WritableAt(definition + 4) &&
         WritableAt(definition + 0x4c);
}

bool HasInventoryCategory(CTCInventoryBase *inventory, int category) {
  __try {
    auto *base = reinterpret_cast<unsigned char *>(inventory);
    auto *first = *reinterpret_cast<unsigned char **>(base + 0x20);
    auto *last = *reinterpret_cast<unsigned char **>(base + 0x24);
    uintptr_t begin = reinterpret_cast<uintptr_t>(first);
    uintptr_t end = reinterpret_cast<uintptr_t>(last);
    if (!begin || end < begin || end - begin > 256u * 0x2cu || (end - begin) % 0x2c)
      return false;
    for (uintptr_t cursor = begin; cursor < end; cursor += 0x2c) {
      if (*reinterpret_cast<int *>(cursor + 0x1c) != category) continue;
      return UsableDefinition(*reinterpret_cast<unsigned char **>(cursor + 0x14));
    }
    return false;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return false;
}
// Temporary test only: the game recreates category sizes when loading a save.
static bool ExpandInventoryCategoryForTest(CTCInventoryBase *inventory, int category) {
  const unsigned char expected[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x14, 0x33, 0xc0};
  __try {
    if (!inventory || memcmp(reinterpret_cast<const void *>(0x5C2AA9), expected, sizeof(expected)) != 0)
      return false;
    auto *base = reinterpret_cast<unsigned char *>(inventory);
    uintptr_t begin = reinterpret_cast<uintptr_t>(*reinterpret_cast<unsigned char **>(base + 0x20));
    uintptr_t end = reinterpret_cast<uintptr_t>(*reinterpret_cast<unsigned char **>(base + 0x24));
    if (!begin || end < begin || end - begin > 256u * 0x2cu || (end - begin) % 0x2c)
      return false;
    for (uintptr_t cursor = begin; cursor < end; cursor += 0x2c) {
      if (*reinterpret_cast<int *>(cursor + 0x1c) != category) continue;
      if (!UsableDefinition(*reinterpret_cast<unsigned char **>(cursor + 0x14))) return false;
      auto *items = reinterpret_cast<unsigned char *>(cursor + 8);
      uintptr_t first = reinterpret_cast<uintptr_t>(*reinterpret_cast<void **>(items));
      uintptr_t last = reinterpret_cast<uintptr_t>(*reinterpret_cast<void **>(items + 4));
      if (last < first || (last - first) % 0x14 || (last - first) / 0x14 > 4096) return false;
      if ((last - first) / 0x14 < 200)
        // std::vector<NInventory::CItem>::resize
        CallMethod<0x5C2AA9, void *, int>(items, 200);
      first = reinterpret_cast<uintptr_t>(*reinterpret_cast<void **>(items));
      last = reinterpret_cast<uintptr_t>(*reinterpret_cast<void **>(items + 4));
      return first && last >= first && (last - first) / 0x14 >= 200;
    }
  } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
  return false;
}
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
    "bRegionLocking",   "bSkipCutscenes",      "bKeepSummonCreature"};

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
  CIniReader user((char *)MOD_USER_INI);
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
  case RT_QUEST_REGIONS: value = *(bool *)0x1375741; return true;
  case RT_REGION_LOCKING: value = NGlobalConsole::GEnableRegionLockingSaveSystem; return true;
  case RT_SKIP_CUTSCENES: value = GameFlow::SkipCutscenes(); return true;
  case RT_KEEP_SUMMON_CREATURE: value = keepSummonCreature; return true;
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
  case RT_QUEST_REGIONS: *(bool *)0x1375741 = value; break;
  case RT_REGION_LOCKING: NGlobalConsole::GEnableRegionLockingSaveSystem = value; break;
  case RT_SKIP_CUTSCENES: GameFlow::SetSkipCutscenes(value); break;
  case RT_KEEP_SUMMON_CREATURE: SetKeepSummonCreature(value); break;
  }
}

// Runs on every world update; applies the saved toggles once the world is
// ready and again after each load.
static void UpdateRememberedToggles(CWorld *wrld) {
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

static void UpdateSheathedItems(CThing *hero) {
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

static FableMenu *g_pMenu = nullptr;
#ifdef _DEBUG
std::vector<std::string> disabledQuestNames;
CQuestManager *disabledQuestOwner = nullptr;
#endif

FableMenu &GetMenu() {
  if (!g_pMenu) {
    g_pMenu = new FableMenu();
  }
  return *g_pMenu;
}

static CLang *g_pLang = nullptr;

CLang &GetLang() {
  if (!g_pLang) {
    g_pLang = new CLang();
    g_pLang->SetLanguage(SettingsMgr->language);
  }
  return *g_pLang;
}

bool FableMenu::ms_bFreeCam = false;
bool FableMenu::m_bCustomCameraPos = false;
bool FableMenu::ms_bDisableHUD = false;
bool FableMenu::m_bCustomCameraFOV = false;
bool FableMenu::ms_bChangeTime = false;
bool FableMenu::ms_bDisableCreateParticle = false;
float FableMenu::m_fTime = 0.0f;
std::vector<std::unique_ptr<CIntelligentPointer>> FableMenu::m_vCreatedParticles;
std::vector<std::unique_ptr<CIntelligentPointer>> FableMenu::m_vAttachedParticles;
bool FableMenu::ms_bSlowmotion = false;

PatchGuard::PatchGuard(CodePatches::Id id) : unavailable(!CodePatches::Available(id)) {
  if (unavailable)
    ImGui::BeginDisabled();
}

PatchGuard::~PatchGuard() {
  if (!unavailable)
    return;
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("Patches", "patch_unavailable",
                                 "Not available: the game code here differs from the supported Fable.exe.")
                     .c_str());
}

void ShowHelpMarker(const char *desc) {
  ImGui::TextDisabled("(?)");
  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
    ImGui::TextUnformatted(desc);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
}

void ShowWarnMarker(const char *desc) {
  ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f), "(!)");
  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
    ImGui::TextUnformatted(desc);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
}

bool ConfirmButton(const char *label, const char *question, const ImVec2 &size) {
  bool confirmed = false;
  const std::string title =
      GetLang().ReadString("Confirm", "confirm_title", "Are you sure?") +
      "###confirm";

  ImGui::PushID(label);
  if (ImGui::Button(label, size))
    ImGui::OpenPopup(title.c_str());

  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  if (ImGui::BeginPopupModal(title.c_str(), nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
    ImGui::TextUnformatted(question);
    ImGui::PopTextWrapPos();
    ImGui::Separator();
    if (ImGui::Button(
            GetLang().ReadString("Confirm", "confirm_yes", "Yes").c_str(),
            {8 * ImGui::GetFontSize(), 0})) {
      confirmed = true;
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(
            GetLang().ReadString("Confirm", "confirm_cancel", "Cancel").c_str(),
            {8 * ImGui::GetFontSize(), 0}))
      ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  ImGui::PopID();
  return confirmed;
}

bool DeveloperMode() { return SettingsMgr->bDeveloperMode; }

static std::string ToLowerUTF8(const char *text) {
  int len = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
  if (len <= 1)
    return text;

  std::wstring wide(len, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text, -1, &wide[0], len);
  CharLowerBuffW(&wide[0], len - 1);

  int size =
      WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, NULL, 0, NULL, NULL);
  std::string result(size, '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &result[0], size, NULL,
                      NULL);
  result.pop_back();
  return result;
}

// ImGuiTextFilter ignores case only for latin letters, so compare lowercase
// copies of both the filter and the text
bool PassFilterNoCase(const ImGuiTextFilter &filter, const char *text) {
  if (!filter.IsActive())
    return true;

  struct LowerFilter {
    std::string source;
    ImGuiTextFilter filter;
  };
  static std::map<const ImGuiTextFilter *, LowerFilter> lowerFilters;

  LowerFilter &lower = lowerFilters[&filter];
  if (lower.source != filter.InputBuf) {
    lower.source = filter.InputBuf;
    std::string lowered = ToLowerUTF8(filter.InputBuf);
    strncpy_s(lower.filter.InputBuf, lowered.c_str(), _TRUNCATE);
    lower.filter.Build();
  }
  return lower.filter.PassFilter(ToLowerUTF8(text).c_str());
}

std::map<std::string, Translation> object_dir;
std::map<std::string, Translation> crt_dir;
std::map<std::string, Translation> attack_dir;
std::map<std::string, Translation> brain_dir;
std::map<std::string, Translation> expressions_dir;
std::map<std::string, Translation> creature_animations_dir;
std::map<std::string, Translation> factions_dir;
std::map<std::string, Translation> building_dir;
std::map<std::string, Translation> holysites_dir;
std::map<std::string, Translation> quests_dir;
std::map<std::string, Translation> weapons_dir;

std::map<std::string, Translation> creature_modes_dir;
std::map<std::string, Translation> player_modes_dir;

std::map<std::string, std::string> object_original_to_id;
std::map<std::string, std::string> crt_original_to_id;
int dictionaryGeneration = 0;

std::pair<std::string, Translation>
getById(const std::map<std::string, Translation> &map, int id) {
  std::string key = std::to_string(id);
  auto it = map.find(key);
  if (it != map.end()) {
    return *it;
  }
  return std::pair<std::string, Translation>();
}


std::vector<CThing*> GetRegionThings(int type)
{
    std::vector<CThing*> result;
    CWorld* world = Game::World();
    if (!world) return result;

    CThingSearchTools* search = world->GetThingSearchTools();
    if (!search) return result;

    FableList* fableList = search->PeekTypeList(type);
    if (!fableList || !fableList->head) return result;

    FableList::Node* endNode = fableList->head;
    FableList::Node* currNode = endNode->next;

    int safetyCounter = 0;
    int skipped = 0, skippedIndex = 0;
    while (currNode != endNode && currNode != nullptr && safetyCounter < 10000) {
        CThing* thing = currNode->value;
        if (thing && thing->HasDefinition()) {
            result.push_back(thing);
        } else if (thing) {
            skippedIndex = thing->GetDefIndex();
            skipped++;
        }
        currNode = currNode->next;
        safetyCounter++;
    }

    // called every frame, so report only a change
    static int lastSkipped = 0;
    if (skipped && skipped != lastSkipped) {
        LogWarning("Region list %d: %d things without a definition (index %d)",
                   type, skipped, skippedIndex);
        lastSkipped = skipped;
    }
    return result;
}

CThing *RegionThing(CThing *thing, int type) {
  if (!thing)
    return nullptr;
  const auto things = GetRegionThings(type);
  return std::find(things.begin(), things.end(), thing) != things.end() ? thing : nullptr;
}

CTCVillage *NearestVillage() {
  CPlayer *plr = Game::MainPlayer();
  return plr ? plr->GetPNearestTCVillage() : nullptr;
}

static bool IsDeadBody(const CThing* thing)
{
    const auto* bytes = reinterpret_cast<const unsigned char*>(thing);
    return IsVisibleDeadCreature(*reinterpret_cast<const uint32_t*>(bytes + 0x6c), bytes[0x91]);
}

bool IsDeadOrBody(const CThing* thing)
{
    const auto* bytes = reinterpret_cast<const unsigned char*>(thing);
    return (bytes[0x91] & 1) != 0 || IsDeadBody(thing);
}

std::vector<CThing*> GetRegionDeadCreatures(CThingSearchTools* search)
{
    std::vector<CThing*> result;
    if (!search) return result;
    auto* list = search->PeekClassList();
    if (!list || !list->head) return result;
    auto* head = list->head;
    auto* node = head->next;
    for (int count = 0; node && node != head && count < 10000; ++count, node = node->next) {
        if (node->value && IsDeadBody(node->value))
            result.push_back(node->value);
    }
    return result;
}

void RegisterReverseLookup(const std::string &id, const Translation &trans,
                           const std::string &filename) {
  if (filename == "obj.csv") {
    object_original_to_id[trans.original] = id;
  } else if (filename == "crt.csv") {
    crt_original_to_id[trans.original] = id;
  }
}

// internal name -> (translation, note) from FableMenu\lang\<code>\<list>.csv
static std::map<std::string, std::pair<std::string, std::string>>
LoadNames(const std::string &filename) {
  std::map<std::string, std::pair<std::string, std::string>> names;
  if (GetLang().Code() == "en")
    return names;

  // a language may leave lists out, those keep the internal names
  CCsvReader reader(
      (GetModDir() + "lang\\" + GetLang().Code() + "\\" + filename).c_str(),
      true);
  if (!reader.OpenCsv()) {
    LogDebug("No %s for %s, internal names are shown", filename.c_str(),
             GetLang().Code().c_str());
    return names;
  }

  std::vector<std::string> columns;
  while (!(columns = reader.ReadLine()).empty()) {
    if (columns.size() >= 2 && !columns[1].empty())
      names.emplace(
          columns[0],
          std::make_pair(columns[1], columns.size() > 2 ? columns[2] : ""));
  }
  return names;
}

bool LoadDictionary(DictionaryInfo &dictInfo) {
  CCsvReader reader((GetModDir() + "data\\" + dictInfo.filename).c_str(), true);
  if (!reader.OpenCsv()) {
    LogError("Failed to open %sdata\\%s", GetModDir().c_str(),
             dictInfo.filename.c_str());
    Notifications->SetNotificationTime(5000);
    Notifications->PushNotification(
        GetLang()
            .ReadString("Lists", "list_open_failed", "Failed to open %s")
            .c_str(),
        dictInfo.filename.c_str());
    return false;
  }

  auto names = LoadNames(dictInfo.filename);
  int translated = 0;
  std::vector<std::string> columns;
  while (!(columns = reader.ReadLine()).empty()) {
    if (columns.size() < 2)
      continue;

    // id, internal name, then optional crash and limited flags
    Translation trans;
    trans.original = columns[1];
    trans.translate = columns[1];
    auto name = names.find(columns[1]);
    if (name != names.end()) {
      trans.translate = name->second.first;
      trans.note = name->second.second;
      translated++;
    }
    trans.crash = columns.size() > 2 ? columns[2] : "";
    trans.limited = columns.size() > 3 ? columns[3] : "0";

    dictInfo.dictionary[columns[0]] = trans;
    RegisterReverseLookup(columns[0], trans, dictInfo.filename);
  }

  LogDebug("%s: %d entries, %d translated", dictInfo.filename.c_str(),
           (int)dictInfo.dictionary.size(), translated);
  return true;
}

void LoadAllDictionaries() {
  std::vector<DictionaryInfo> dictionaries = {
      {"creature_animations.csv", creature_animations_dir},
      {"factions.csv", factions_dir},
      {"expressions.csv", expressions_dir},
      {"player_modes.csv", player_modes_dir},
      {"creature_modes.csv", creature_modes_dir},
      {"brain.csv", brain_dir},
      {"attack.csv", attack_dir},
      {"building.csv", building_dir},
      {"holysites.csv", holysites_dir},
      {"obj.csv", object_dir},
      {"crt.csv", crt_dir},
      {"quests.csv", quests_dir},
      {"weapons.csv", weapons_dir}};

  object_original_to_id.clear();
  crt_original_to_id.clear();
  for (auto &dict : dictionaries) {
    dict.dictionary.clear();
    LoadDictionary(dict);
  }
  ++dictionaryGeneration;

  // The weapon picker shows names by row id, so the table must follow the list
  for (int i = 0; i < NUM_CREATURE_WEAPONS; ++i) {
    const auto entry = getById(weapons_dir, i);
    if (!isPairEmpty(entry) && entry.second.original != szCreatureWeapons[i]) {
      LogWarning("weapons.csv row %d is %s, expected %s", i, entry.second.original.c_str(),
                 szCreatureWeapons[i]);
      break;
    }
  }
}

FableMenu::FableMenu() { sprintf(szFactionName, szFactions[0]); }

void FableMenu::OnActivate() { m_bIsActive ^= 1; }

void FableMenu::OnHotkey(int key) {
  if (m_bPressingKey || (m_bIsActive && ImGui::GetIO().WantTextInput))
    return;
  for (int i = 0; i < HK_COUNT; i++) {
    if (SettingsMgr->iHotkeys[i] == key)
      m_nPendingHotkeys |= 1u << i;
  }
}

static void NotifyHotkeyToggle(const std::string &name, bool on) {
  Notifications->SetNotificationTime(1500);
  Notifications->PushNotification(
      "%s: %s", name.c_str(),
      on ? GetLang().ReadString("Hotkeys", "hotkey_on", "On").c_str()
         : GetLang().ReadString("Hotkeys", "hotkey_off", "Off").c_str());
}

void FableMenu::ProcessHotkeys(CWorld *wrld) {
  const unsigned pending = m_nPendingHotkeys.exchange(0);
  if (!pending || !wrld)
    return;

  if (pending & (1u << HK_HERO_GOD_MODE)) {
    NGlobalConsole::HeroGodMode = !NGlobalConsole::HeroGodMode;
    RememberToggle(RT_HERO_GOD_MODE, NGlobalConsole::HeroGodMode);
    NotifyHotkeyToggle(
        GetLang().ReadString("Misc", "misc_hero_god", "Hero God Mode"),
        NGlobalConsole::HeroGodMode);
  }
  if (pending & (1u << HK_INFINITE_WILL)) {
    m_bInfiniteWill = !m_bInfiniteWill;
    RememberToggle(RT_INFINITE_WILL, m_bInfiniteWill);
    NotifyHotkeyToggle(
        GetLang().ReadString("Misc", "misc_inf_will", "Infinite Will"),
        m_bInfiniteWill);
  }
  if (pending & (1u << HK_SLOWMOTION)) {
    if (CBulletTimeManager *time = wrld->GetBulletTime()) {
      time->m_bActive = !time->m_bActive;
      ms_bSlowmotion = time->m_bActive;
      NotifyHotkeyToggle(
          GetLang().ReadString("Misc", "misc_slowmotion", "Slowmotion"),
          ms_bSlowmotion);
    }
  }
  if (pending & (1u << HK_TELEPORT_TO_CAMERA)) {
    CPlayer *plr =
        Game::MainPlayer();
    CThing *t = plr ? plr->GetCharacterThing() : nullptr;
    if (t && TheCamera && !ThingTransform::MoveTo(t, TheCamera->pos))
      LogWarning("The hero was not moved to the camera: no map is loaded there");
  }
  if (pending & (1u << HK_TOGGLE_HUD)) {
    if (CHUD *hud = GetHud()) {
      hud->m_bDisplay = !hud->m_bDisplay;
      RememberToggle(RT_DISPLAY_HUD, hud->m_bDisplay);
    }
  }
  const auto toggle = [&](int key, bool &value, int remember, const char *section,
                          const char *id, const char *name) {
    if (!(pending & (1u << key)))
      return;
    value = !value;
    if (remember >= 0)
      RememberToggle(remember, value);
    NotifyHotkeyToggle(GetLang().ReadString(section, id, name), value);
  };
  toggle(HK_INFINITE_HEALTH, m_bGodMode, RT_INFINITE_HEALTH, "Misc", "misc_inf_health", "Infinite Health");
  toggle(HK_HERO_JUMP, NGlobalConsole::EnableHeroJump, RT_HERO_JUMP, "Misc", "misc_hero_jump", "Enable Hero Jump");
  toggle(HK_HERO_SPRINT, NGlobalConsole::EnableHeroSprint, RT_HERO_SPRINT, "Misc", "misc_hero_sprint", "Enable Hero Sprint");
  toggle(HK_ENEMY_GOD_MODE, NGlobalConsole::EnemyGodMode, RT_ENEMY_GOD_MODE, "World", "world_enemy_god_mode", "Enemy God Mode");
  if (CPlayer *plr = Game::MainPlayer())
    if (bool *kill = plr->KillMode())
      toggle(HK_KILL_MODE, *kill, -1, "World", "world_kill_mode", "Kill Mode");
  if (pending & (1u << HK_QUICK_SAVE)) {
    const bool queued = !GameFlow::Busy() && GameFlow::SaveBlocked() == GameFlow::SaveBlock::None &&
                        GameFlow::Request(GameFlow::Action::Save);
    Notifications->SetNotificationTime(2000);
    Notifications->PushNotification(
        "%s", queued ? GetLang().ReadString("Hotkeys", "hotkey_saving", "Saving to AutoSave").c_str()
                     : GetLang().ReadString("Hotkeys", "hotkey_save_blocked", "The game can't be saved now").c_str());
  }
}

void FableMenu::ShowStartupHint() {
  Notifications->SetNotificationTime(5500);
  Notifications->PushNotification(
      GetLang()
          .ReadString("Menu", "menu_running",
                      "FableMenu %s is running! Press %s to open the menu.")
          .c_str(),
      FABLEMENU_VERSION, eKeyboardMan::KeyToString(SettingsMgr->iMenuOpenKey));
}

void FableMenu::Draw() {
  // waiting for a key only makes sense while the keys page is on screen
  if (!m_bIsActive || !m_bSubmenuActive[SM_Settings])
    m_bPressingKey = false;

  // stays on screen with the menu closed, to walk up to a wall
  DrawNavWalls();

  if (!m_bIsActive)
    return;

  // Lists are only used while drawing, so load them here on first open
  static bool dictionariesLoaded = false;
  if (!dictionariesLoaded) {
    dictionariesLoaded = true;
    LoadAllDictionaries();
  }

  ImGui::GetIO().MouseDrawCursor = true;

  ImGui::Begin(GetLang()
                   .ReadString("Window", "main_window", "FableMenu by ermaccer")
                   .c_str(),
               &m_bIsActive, ImGuiWindowFlags_MenuBar);
  {
    ImGui::SetWindowSize({600, 500}, ImGuiCond_Once);
    if (ImGui::BeginMenuBar()) {
      if (ImGui::BeginMenu(GetLang()
                               .ReadString("Menu", "menu_settings", "Settings")
                               .c_str())) {
        m_bSubmenuActive[SM_Settings] = true;
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu(
              GetLang().ReadString("Menu", "menu_help", "Help").c_str())) {
        if (ImGui::MenuItem(
                GetLang()
                    .ReadString("Menu", "menu_help_creatures", "Creature List")
                    .c_str())) {
          m_bSubmenuActive[SM_Creature_List] = true;
        }
        if (ImGui::MenuItem(
                GetLang()
                    .ReadString("Menu", "menu_help_particles", "Particle List")
                    .c_str())) {
          m_bSubmenuActive[SM_Particle_List] = true;
        }
        if (ImGui::MenuItem(
                GetLang()
                    .ReadString("Menu", "menu_help_objects", "Objects List")
                    .c_str())) {
          m_bSubmenuActive[SM_Object_List] = true;
        }
        if (ImGui::BeginMenu(
                GetLang().ReadString("Menu", "menu_about", "About").c_str())) {
          ImGui::MenuItem(
              (GetLang().ReadString("Menu", "menu_about_version", "Version") +
               ": " FABLEMENU_VERSION)
                  .c_str());
          ImGui::MenuItem(
              (GetLang().ReadString("Menu", "menu_about_date", "Date") +
               ": " __DATE__)
                  .c_str());
          ImGui::EndMenu();
        }
        ImGui::EndMenu();
      }
      ImGui::EndMenuBar();
    }

    if (InGame()) {
      if (ImGui::BeginTabBar("##tabs")) {
        if (ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_hero", "Hero").c_str())) {
          DrawHeroTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_cheats", "Cheats").c_str())) {
          DrawCheatsTab();
          ImGui::EndTabItem();
        }
        if (DeveloperMode() &&
            ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_player", "Player").c_str())) {
          DrawPlayerTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
                GetLang()
                    .ReadString("Tabs", "tab_creatures", "Creatures")
                    .c_str())) {
          DrawCreaturesTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
                GetLang()
                    .ReadString("Tabs", "tab_objects", "Objects")
                    .c_str())) {
          DrawObjectsTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_camera", "Camera").c_str())) {
          DrawCameraTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_world", "World").c_str())) {
          DrawWorldTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_quest", "Quest").c_str())) {
          DrawQuestTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_misc", "Misc.").c_str())) {
          DrawMiscTab();
          ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
      }
    } else
      ImGui::TextWrapped(
          "%s", GetLang().ReadString("Preload", "not_ready", "Not ready!").c_str());
  }
  ImGui::End();

  if (m_bSubmenuActive[SM_Settings])
    DrawSettings();

  DrawWorldPick();

  if (m_bSubmenuActive[SM_Particle_List])
    DrawParticleList();

  if (m_bSubmenuActive[SM_Creature_List])
    DrawCreatureList();

  if (m_bSubmenuActive[SM_Object_List])
    DrawObjectList();
}

void FableMenu::Process() {
  CodePatches::Set(CodePatches::CameraFov, m_bCustomCameraFOV);
  CodePatches::Set(CodePatches::FreezeTime, ms_bChangeTime);
  CodePatches::Set(CodePatches::NoBodyguardsLimit, m_bNoBodyGuardsLimit);

  // fade out and RegionLoadScreenWasFadedOut, together with the progress display
  const bool forceLoad = CodePatches::Set(CodePatches::ForceLoadRegion, m_bForceLoadRegion) && m_bForceLoadRegion;
  if (forceLoad) {
    *(int *)NProgressDisplay::PProgressDisplay = 0;
  } else if (!*(int *)NProgressDisplay::PProgressDisplay) {
    // on the game's own object, which makes the display and keeps it
    NProgressDisplay::InitialiseProgressDisplay(NProgressDisplay::Instance);
  }
}

static CThing *FindAppearanceThing(CThing *target) {
  for (int type : {1, 3, 5}) {
    const auto things = GetRegionThings(type);
    if (std::find(things.begin(), things.end(), target) != things.end())
      return target;
  }
  CPlayer *plr = Game::MainPlayer();
  CThing *hero = plr ? plr->GetCharacterThing() : nullptr;
  CTCCarrying *carrying = hero ? (CTCCarrying *)hero->GetTC(TCI_CARRYING) : nullptr;
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!carrying || !defs)
    return nullptr;
  for (const char *slot : {"CARRY_SLOT_PRIMARY_SHEATHE", "CARRY_SLOT_SECONDARY_SHEATHE",
                           "CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND"}) {
    CCharString name((char *)slot);
    const int index = defs->GetDefGlobalIndexFromName(&name);
    if (index >= 0 && carrying->GetThingInCarrySlot(index) == target)
      return target;
  }
  return nullptr;
}

void HookWorldUpdate() {
  if (!InGame()) {
    UpdateRememberedToggles(nullptr);
    Travel::Update(nullptr);
    GameFlow::Update(nullptr);
    WorldActions::Update(nullptr, true);
    CharacterAppearance::Update(nullptr, true, FindAppearanceThing);
    HeroTattoos::Update(nullptr, true);
    HeroHands::Update(nullptr);
    MapMarks::Update(nullptr);
    NpcWeapons::Update(nullptr);
    HeroWeapons::Update(nullptr);
    HeroAbilities::Update(nullptr, true);
    HeroProgress::Update(nullptr, nullptr, true);
    BuildGhost::Forget();
    Placement::Update(nullptr);
    HeroPreview::Update(nullptr, false);
    UpdateSheathedItems(nullptr);
    if (givePotionState.load() == 1 || givePotionState.load() == 2)
      givePotionState.store(4);
    return;
  }

  CWorld *wrld = Game::World();
  UpdateRememberedToggles(wrld);
  Travel::Update(wrld);
  GameFlow::Update(wrld);
  WorldActions::Update(wrld, !wrld || wrld->isLoadRegion() || wrld->isLoadSave());
  // the preview lives only while the building window is in use
  if (!wrld || wrld->isLoadRegion() || wrld->isLoadSave() || !GetMenu().m_bIsActive ||
      !buildWindowOpen || !FreeCamera::EditorMode())
    BuildGhost::Cancel();
  Placement::Update(wrld);
  HeroPreview::Update(wrld, GetMenu().m_bIsActive);
  if (wrld) {
    CBulletTimeManager *time = wrld->GetBulletTime();
    if (wrld->isLoadRegion()) {
      for (auto &particle : FableMenu::m_vAttachedParticles) {
        CThing *thing = **particle;
        if (thing && thing->isThingAlive()) {
          CTCDParticleEmitter *attached =
              (CTCDParticleEmitter *)thing->GetTC(TCI_PARTICLE_EMITTER);
          if (attached)
            attached->ClearAttachments();
        }
      }
      FableMenu::m_vAttachedParticles.clear();
      FableMenu::m_vCreatedParticles.clear();

      if (time && FableMenu::ms_bSlowmotion && time->m_bActive)
        time->m_bActive = 0;
    } else {
      if (time && FableMenu::ms_bSlowmotion && !time->m_bActive)
        time->m_bActive = 1;
    }

    CPlayer *plr =
        Game::MainPlayer();
    CharacterAppearance::Update(plr ? plr->GetCharacterThing() : nullptr,
                                wrld->isLoadRegion() || wrld->isLoadSave(),
                                FindAppearanceThing);
    HeroTattoos::Update(plr ? plr->GetCharacterThing() : nullptr,
                        wrld->isLoadRegion() || wrld->isLoadSave());
    HeroHands::Update(wrld);
    MapMarks::Update(wrld);
    RestoreEffectSwaps();
    NpcWeapons::Update(wrld);
    HeroWeapons::Update(wrld);
    HeroAbilities::Update(plr ? plr->GetCharacterThing() : nullptr,
                          wrld->isLoadRegion() || wrld->isLoadSave());
    HeroProgress::Update(plr ? plr->GetCharacterThing() : nullptr, wrld->GetScriptInterface(),
                         wrld->isLoadRegion() || wrld->isLoadSave());
    if (givePotionState.load() == 1 || givePotionState.load() == 2) {
      static int giveIndex = 0;
      if (givePotionState.load() == 1) {
        giveIndex = 0;
        givePotionState.store(2);
      }
      CThing *hero = plr ? plr->GetCharacterThing() : nullptr;
      CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
      const int group = givePotionGroups.load();
      while (giveIndex < IM_ARRAYSIZE(giveItems) && !MatchesGiveGroup(giveIndex, group))
        ++giveIndex;
      if (giveIndex >= IM_ARRAYSIZE(giveItems)) {
        givePotionState.store(3);
      } else {
      const int itemGroup = giveIndex < IM_ARRAYSIZE(giveItems) ? giveItems[giveIndex].group : 0;
      if (!hero || hero != givePotionHero.load() || !defs || wrld->isLoadRegion() ||
          wrld->isLoadSave() || giveItemCancel.load()) {
        givePotionState.store(4);
      } else if (itemGroup >= 29 && itemGroup <= 31) {
        bool learned = false;
        bool styleAvailable = false;
        const char *itemName = giveItems[giveIndex].name;
        if (!giveItemDryRun.load() && itemGroup == 29) {
          auto *inventory = (CTCInventoryBase *)hero->GetTC(TCI_INVENTORY);
          const unsigned char expectedCount[] = {0x55, 0x8b, 0xec, 0x51, 0x51, 0x53, 0x56, 0x33, 0xf6, 0x39, 0x75, 0x08};
          for (const auto &style : giveStyleCards) {
            if (strcmp(itemName, style.model) != 0) continue;
            if (inventory && memcmp(reinterpret_cast<const void *>(0x5BDF08), expectedCount, sizeof(expectedCount)) == 0) {
              CCharString card(const_cast<char *>(style.card));
              int id = defs->GetDefGlobalIndexFromName(&card);
              if (id > 0) {
                styleAvailable = CallMethodAndReturn<int, 0x5BDF08, CTCInventoryBase *, int>(inventory, id) > 0;
                const unsigned char expectedAdd[] = {0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x08, 0x56, 0x8b, 0xf1, 0x8b, 0xcb};
                const unsigned char expectedCategory[] = {0xe8, 0xfb, 0xfc, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x09};
                if (!styleAvailable && memcmp(reinterpret_cast<const void *>(0x5BF32D), expectedAdd, sizeof(expectedAdd)) == 0 &&
                    memcmp(reinterpret_cast<const void *>(0x5D97B0), expectedCategory, sizeof(expectedCategory)) == 0) {
                  int category = FASTCallAndReturn<int, 0x5D97B0, int>(id);
                  bool ready = category >= 0 && HasInventoryCategory(inventory, category);
                  if (ready && giveExpandSlots.load()) ready = ExpandInventoryCategoryForTest(inventory, category);
                  if (ready) styleAvailable = CallMethodAndReturn<bool, 0x5BF32D, CTCInventoryBase *, int, int, bool, bool, int, bool>(inventory, id, 1, false, false, -1, true);
                }
              }
            }
            break;
          }
        } else if (!giveItemDryRun.load() && itemGroup == 30) {
          for (int i = 0; i < IM_ARRAYSIZE(giveAbilityNames); ++i) {
            if (strcmp(itemName, giveAbilityNames[i]) == 0) {
              hero->LearnAbility(static_cast<EHeroAbility>(i + 1), true, -1, true);
              learned = true;
              break;
            }
          }
        } else if (!giveItemDryRun.load() && itemGroup == 31) {
          for (const char *expression : expressionNames) {
            std::string definition = std::string("OBJECT_") + expression + "_DUMMY";
            if (definition == itemName) {
              CCharString name(const_cast<char *>(expression));
              hero->LearnExpression(&name, -1, true);
              learned = true;
              break;
            }
          }
        }
        giveItemResults[giveIndex].store(styleAvailable ? 9 : learned ? 8 : 5);
        LogInfo("Giving item %s: %s", itemName,
                styleAvailable ? "style card available" : learned ? "learning requested" : "not tested: special definition");
        ++giveIndex;
      } else {
      ETCInterfaceType inventoryType = itemGroup == 2 || itemGroup == 3 || itemGroup == 11 || itemGroup == 12 || itemGroup == 16 || itemGroup == 17 || itemGroup == 18 || itemGroup == 21 || itemGroup == 22 || itemGroup == 28 ? TCI_INVENTORY_WEAPONS
          : (itemGroup >= 4 && itemGroup <= 8) || itemGroup == 13 ? TCI_INVENTORY_CLOTHING : TCI_INVENTORY;
      auto *inventory = hero ? (CTCInventoryBase *)hero->GetTC(inventoryType) : nullptr;
      const unsigned char expected[] = {0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d,
                                        0x08, 0x56, 0x8b, 0xf1, 0x8b, 0xcb};
      const unsigned char expectedCategory[] = {0xe8, 0xfb, 0xfc, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x09};
      const unsigned char expectedCount[] = {0x55, 0x8b, 0xec, 0x51, 0x51, 0x53, 0x56, 0x33, 0xf6, 0x39, 0x75, 0x08};
      const unsigned char expectedSpecial[] = {0x51, 0xe8, 0xba, 0xfb, 0xff, 0xff, 0x84, 0xc0, 0x74, 0x32};
      if (!hero || hero != givePotionHero.load() || !defs || !inventory ||
          wrld->isLoadRegion() || wrld->isLoadSave() || giveItemCancel.load() ||
          memcmp(reinterpret_cast<const void *>(0x5BF32D), expected, sizeof(expected)) != 0 ||
          memcmp(reinterpret_cast<const void *>(0x5D97B0), expectedCategory, sizeof(expectedCategory)) != 0 ||
          memcmp(reinterpret_cast<const void *>(0x5BDF08), expectedCount, sizeof(expectedCount)) != 0 ||
          memcmp(reinterpret_cast<const void *>(0x5D98F0), expectedSpecial, sizeof(expectedSpecial)) != 0) {
        givePotionState.store(4);
      } else {
        if (giveIndex < IM_ARRAYSIZE(giveItems)) {
          CCharString name((char *)giveItems[giveIndex].name);
          int id = defs->GetDefGlobalIndexFromName(&name);
          LogInfo("Giving item %s (id %d)", giveItems[giveIndex].name, id);
          int category = id > 0 ? FASTCallAndReturn<int, 0x5D97B0, int>(id) : -1;
          bool special = id > 0 && FASTCallAndReturn<bool, 0x5D98F0, int>(id);
          bool compatible = !special && category >= 0 && HasInventoryCategory(inventory, category);
          if (!compatible && !special && category >= 0) {
            for (auto type : {TCI_INVENTORY, TCI_INVENTORY_AUGMENT, TCI_INVENTORY_WEAPONS, TCI_INVENTORY_CLOTHING, TCI_INVENTORY_QUESTS}) {
              auto *candidate = (CTCInventoryBase *)hero->GetTC(type);
              if (candidate && HasInventoryCategory(candidate, category)) {
                inventory = candidate;
                compatible = true;
                break;
              }
            }
          }
          bool dryRun = giveItemDryRun.load();
          if (compatible && !dryRun && giveExpandSlots.load()) {
            compatible = ExpandInventoryCategoryForTest(inventory, category);
            if (!compatible) LogInfo("Giving item %s: inventory expansion unavailable", giveItems[giveIndex].name);
          }
          bool added = compatible && !dryRun && CallMethodAndReturn<bool, 0x5BF32D, CTCInventoryBase *, int, int, bool, bool, int, bool>(
                                      inventory, id, 1, false, false, -1, true);
          int previousCount = compatible && !dryRun && !added
              ? CallMethodAndReturn<int, 0x5BDF08, CTCInventoryBase *, int>(inventory, id) : 0;
          int result = dryRun && compatible ? 3 : added ? 1 : previousCount > 0 ? 4 : compatible && !dryRun ? 7 : 2;
          LogInfo("Giving item %s: %s (category %d, existing %d, compatible %d)", giveItems[giveIndex].name,
                  result == 3 ? "category available" : added ? "added" : "failed", category, previousCount, compatible ? 1 : 0);
          giveItemResults[giveIndex].store(result);
          ++giveIndex;
        } else givePotionState.store(3);
      }
      }
      }
    }
    if (plr) {
      CThing *t = plr->GetCharacterThing();
      UpdateSheathedItems(wrld->isLoadRegion() || wrld->isLoadSave() ? nullptr
                                                                   : t);

      if (GetMenu().m_bIsActive && !GetMenu().m_bFrozeControls) {
        plr->DisableInput();
        GetMenu().m_bFrozeControls = true;
      } else if (!GetMenu().m_bIsActive && GetMenu().m_bFrozeControls) {
        plr->EnableInput();
        GetMenu().m_bFrozeControls = false;
      }

      if (GetMenu().m_bGodMode) {
        if (t)
          t->m_fHealth = 1000.0f;
      }

      if (GetMenu().m_bInfiniteWill) {
        if (t) {
          CTCHeroStats *stats = (CTCHeroStats *)t->GetTC(TCI_HERO_STATS);
          if (stats)
            stats->m_nStamina = 10000;
        }
      }

      if (TheCamera && GetMenu().m_bCustomCameraPos && GetMenu().ms_bFreeCam &&
          GetMenu().m_nFreeCameraMode != FREE_CAMERA_ORIGINAL)
        FreeCamera::Update();
    } else {
      UpdateSheathedItems(nullptr);
    }
  } else {
    UpdateSheathedItems(nullptr);
    if (givePotionState.load() == 1 || givePotionState.load() == 2)
      givePotionState.store(4);
  }
}

void HookRegularUpdate() {
  eMouse::UpdateMouse();
  Notifications->Update();
  GetMenu().Process();

  if (!InGame()) {
#ifdef _DEBUG
    disabledQuestNames.clear();
    disabledQuestOwner = nullptr;
#endif
    GetMenu().ProcessHotkeys(nullptr);
    return;
  }

  CWorld *wrld = Game::World();

  if (wrld) {
    if (wrld->isLoadSave()) {
#ifdef _DEBUG
      disabledQuestNames.clear();
      disabledQuestOwner = nullptr;
#endif
      FableMenu::ms_bDisableCreateParticle = true;
      FableMenu::m_vCreatedParticles.clear();
      FableMenu::m_vAttachedParticles.clear();
    } else if (FableMenu::ms_bDisableCreateParticle) {
      FableMenu::ms_bDisableCreateParticle = false;
    }
  }

  const bool loading = !wrld || wrld->isLoadSave() || wrld->isLoadRegion();
  GetMenu().ProcessHotkeys(loading ? nullptr : wrld);
}

void FableMenu::TakeActionItem(CThing *creature, char *objectName) {
  if (!creature || !objectName)
    return;
  const bool jug = strcmp(objectName, "OBJECT_VILLAGE_TAVERN_JUG") == 0;
  const bool crate = strcmp(objectName, "OBJECT_CRATE_SMALL_EXPLOSIVE_01_USABLE") == 0;
  if (!jug && !crate)
    return;

  const std::string name = objectName;
  WorldActions::QueueOnThing(creature, [name, jug](CWorld *, CThing *creature) {
    const int id = CThing::GetThingID(const_cast<char *>(name.c_str()));
    if (id <= 0)
      return;
    CThing *thing = CreateThing(id, creature->GetPosition(), 0, 0, 0, (char *)"thing");
    if (!thing)
      return;
    CTCBase *action = (CTCBase *)GameMalloc(GameSize::CreatureAction);
    if (!action)
      return;

    creature->ClearQueuedActions();
    creature->FinishCurrentAction();

    if (jug)
      new (action) CCreatureAction_PickUpJugToFill(
          (CCreatureAction_PickUpJugToFill *)action, creature, thing);
    else
      new (action) CCreatureAction_PickUpGenericBox(
          (CCreatureAction_PickUpGenericBox *)action, creature, thing);
    creature->SetCurrentAction(action);
  });
}

bool InGame() { return Game::World() != nullptr; }

bool IsWindowFocused() { return GetMenu().m_bIsFocused; }

char *GetUTF8String(wchar_t *name) {
  static char utf8Buff[2048];
  utf8Buff[0] = 0;
  if (!name)
    return utf8Buff;

  // cut the text, not the bytes, so a character is never split
  int length = static_cast<int>(wcsnlen(name, sizeof(utf8Buff) - 1));
  while (length > 0) {
    if (IS_HIGH_SURROGATE(name[length - 1]) && name[length] != 0) {
      --length;
      continue;
    }
    const int written = WideCharToMultiByte(CP_UTF8, 0, name, length, utf8Buff,
                                            sizeof(utf8Buff) - 1, NULL, NULL);
    if (written > 0) {
      utf8Buff[written] = 0;
      return utf8Buff;
    }
    --length;
  }
  return utf8Buff;
}

static bool SetClipboardText(const char *text) {
  if (!text)
    return false;
  const size_t len = strlen(text) + 1;
  HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len);
  if (!hMem)
    return false;
  void *data = GlobalLock(hMem);
  if (!data) {
    GlobalFree(hMem);
    return false;
  }
  memcpy(data, text, len);
  GlobalUnlock(hMem);
  if (!OpenClipboard(NULL)) {
    GlobalFree(hMem);
    return false;
  }
  EmptyClipboard();
  // the clipboard owns the memory only if this succeeds
  const bool set = SetClipboardData(CF_TEXT, hMem) != NULL;
  if (!set)
    GlobalFree(hMem);
  CloseClipboard();
  return set;
}

void CopyToClipboard(char *name, char *description) {
  if (!SetClipboardText(name))
    return;
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(
      GetLang()
          .ReadString("Lists", "list_notification", "Copied %s to clipboard!")
          .c_str(),
      description);
}

void CopyToClipboard(char *name) { CopyToClipboard(name, name); }

std::string GetClipboardText() {
  std::string result;

  if (!OpenClipboard(nullptr)) {
    return result;
  }

  if (IsClipboardFormatAvailable(CF_TEXT)) {
    HANDLE hData = GetClipboardData(CF_TEXT);
    if (hData != nullptr) {
      char *pszText = static_cast<char *>(GlobalLock(hData));
      if (pszText != nullptr) {
        result = pszText;
        GlobalUnlock(hData);
      }
    }
  }

  CloseClipboard();

  return result;
}


bool ButtonAutoSize(const char *text) {
  return ButtonAutoSize(text, 20.0f, 0.0f);
}

bool ButtonAutoSize(const char *text, float extraWidth, float extraHeight) {
  ImVec2 textSize = ImGui::CalcTextSize(text);
  ImVec2 buttonSize =
      ImVec2(textSize.x + ImGui::GetStyle().FramePadding.x * 2 + extraWidth,
             textSize.y + ImGui::GetStyle().FramePadding.y * 2 + extraHeight);

  return ImGui::Button(text, buttonSize);
}
