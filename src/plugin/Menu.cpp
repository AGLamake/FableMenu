#include "Menu.h"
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
#include <iostream>


#include "../fable/Thing.h"
#include "../fable/DeadCreature.h"
#include "GameTime.h"
#include "GuardRespawn.h"
#include "RememberedToggles.h"
#include "BodyModels.h"
#include "CharacterAppearance.h"
#include "ItemModels.h"
#include "GiveAllItems.h"
#include "../core.h"
#include "../minhook/include/MinHook.h"
#include "../gui/log.h"
#include "../utils/CsvReader.h"
#include "../utils/IniReader.h"
#include "../utils/ModPaths.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <new>
#include <unordered_map>
#include <string>

using namespace Memory::VP;
static std::atomic<bool> hideSheathedWeapons{false};
static std::atomic<int> givePotionState{0};
static std::atomic<int> givePotionGroups{0};
static std::atomic<int> giveItemResults[IM_ARRAYSIZE(giveItems)]{};
static std::atomic<bool> giveItemCancel{false};
static std::atomic<bool> giveItemDryRun{true};
static std::atomic<bool> giveExpandSlots{false};
static std::atomic<CThing *> givePotionHero{nullptr};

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

struct GiveStyleCard {
  const char *model;
  const char *card;
  const char *hairKey = nullptr;
  const char *hairLabel = nullptr;
};
static const GiveStyleCard giveStyleCards[] = {
    {"OBJECT_HERO_HAIR", "OBJECT_HAIRCUT_CARD_01",
     "ap_hair_default", "Default"},
    {"OBJECT_HERO_HAIR_SHORT_01", "OBJECT_HAIRCUT_CARD_SHORT",
     "ap_hair_short", "Short"},
    {"OBJECT_HERO_HAIR_PONYTAIL_01", "OBJECT_HAIRCUT_CARD_PONYTAIL",
     "ap_hair_ponytail", "Ponytail"},
    {"OBJECT_HERO_HAIR_YOUNG_01", "OBJECT_HAIRCUT_CARD_06",
     "ap_hair_young", "Young hero"},
    {"OBJECT_HERO_HAIR_MOHAWK_01", "OBJECT_HAIRCUT_CARD_07",
     "ap_hair_mohawk", "Mohawk"},
    {"OBJECT_HERO_HAIR_PLATS_01", "OBJECT_HAIRCUT_CARD_08",
     "ap_hair_plaits", "Plaits"},
    {"OBJECT_HERO_HAIR_BASIN_01", "OBJECT_HAIRCUT_CARD_MOP",
     "ap_hair_basin", "Basin"},
    {"OBJECT_HERO_HAIR_BUZZ_01", "OBJECT_HAIRCUT_CARD_SHAVED",
     "ap_hair_buzz", "Buzz cut"},
    {"OBJECT_HERO_NO_HAIR_01", "OBJECT_HAIRCUT_CARD_BALD",
     "ap_hair_bald", "Bald"},
    {"OBJECT_HERO_BEARD_01", "OBJECT_BEARD_CARD_01"},
    {"OBJECT_HERO_BEARD_02", "OBJECT_BEARD_CARD_02"},
    {"OBJECT_HERO_BEARD_03", "OBJECT_BEARD_CARD_03"},
    {"OBJECT_HERO_BEARD_MUTTON_01", "OBJECT_BEARD_CARD_04"},
    {"OBJECT_HERO_BEARD_LONG_01", "OBJECT_BEARD_CARD_05"},
    {"OBJECT_HERO_BEARD_CHIN_01", "OBJECT_BEARD_CARD_06"},
    {"OBJECT_HERO_BEARD_STRIP_01", "OBJECT_BEARD_CARD_07"},
    {"OBJECT_HERO_BEARD_TRAMP_01", "OBJECT_BEARD_CARD_08"},
    {"OBJECT_HERO_BEARD_WATSON_01", "OBJECT_BEARD_CARD_09"},
    {"OBJECT_HERO_NO_BEARD_OR_TASH", "OBJECT_BEARD_CARD_CLEAN_SHAVEN"},
    {"OBJECT_HERO_TASHTRADER_01", "OBJECT_TASH_CARD_02"},
    {"OBJECT_HERO_TASHKHG_01", "OBJECT_TASH_CARD_03"},
    {"OBJECT_HERO_TASHSHERIFF_01", "OBJECT_TASH_CARD_04"},
    {"OBJECT_HERO_TASHCHINESE_01", "OBJECT_TASH_CARD_05"},
    {"OBJECT_HERO_TASHSMALL_01", "OBJECT_TASH_CARD_06"},
    {"OBJECT_HERO_TASHSMITH_01", "OBJECT_TASH_CARD_01"},
};

static bool MatchesGiveGroup(int index, int group) {
  if (group >= giveSuitGroupBase) return IsGiveSuitPart(group - giveSuitGroupBase, giveItems[index].name);
  return group == 25 || giveItems[index].group == group;
}

static bool HasInventoryCategory(CTCInventoryBase *inventory, int category) {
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
      auto *definition = *reinterpret_cast<unsigned char **>(cursor + 0x14);
      return definition != nullptr;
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
      if (!*reinterpret_cast<void **>(cursor + 0x14)) return false;
      auto *items = reinterpret_cast<unsigned char *>(cursor + 8);
      uintptr_t first = reinterpret_cast<uintptr_t>(*reinterpret_cast<void **>(items));
      uintptr_t last = reinterpret_cast<uintptr_t>(*reinterpret_cast<void **>(items + 4));
      if (last < first || (last - first) % 0x14 || (last - first) / 0x14 > 4096) return false;
      if ((last - first) / 0x14 < 200)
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

static std::atomic<bool> stopLastGuardTier{false};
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

static bool slotsLimit = false;
static bool fishingAnywhere = false;
static bool disableRegionBounds = false;
static bool creatureDecay = true;

static void SetSlotsLimitDisabled(bool disabled) {
  slotsLimit = disabled;
  if (disabled)
    Nop(0x766D88, 2);
  else
    Patch(0x766D88, {0x7D, 0x38});
}

static void SetLandFishing(bool enabled) {
  fishingAnywhere = enabled;
  Patch(0x7F0210, {(unsigned char)((BYTE)enabled + 0x74)});
}

static void SetRegionBoundsDisabled(bool disabled) {
  disableRegionBounds = disabled;
  if (disabled)
    Patch(0x81F3F6, {0xB0, 0x01});
  else
    Patch(0x81F3F6, {0x8A, 0x44});
}

static void SetCreatureDecay(bool enabled) {
  creatureDecay = enabled;
  Patch<char>(0x8362EA + 1, enabled + 0x84);
}

static void SetHideAutoSave(bool hide) {
  FGlobals::GDoNotCallStartAutoSaveProgress = hide;
  // Patch SaveGameState variable reset
  Patch(0x4A073B, {(BYTE)hide});
}

// Menu toggles kept in user.ini [Toggles] while bRememberToggles is on.
// Toggles of a single creature or object are never kept.
enum eRememberedToggle {
  RT_INFINITE_HEALTH,
  RT_INFINITE_WILL,
  RT_HERO_GOD_MODE,
  RT_HERO_JUMP,
  RT_HERO_SPRINT,
  RT_NO_SLOTS_LIMIT,
  RT_LAND_FISHING,
  RT_NO_REGION_BOUNDS,
  RT_CREATURE_DECAY,
  RT_NO_BODYGUARDS_LIMIT,
  RT_HIDE_AUTOSAVE,
  RT_HIDE_SHEATHED,
  RT_STOP_LAST_GUARD_TIER,
  RT_MINIMAP,
  RT_DISPLAY_HUD,
  RT_ENEMY_GOD_MODE,
  RT_PARTICLES,
  RT_QUEST_REGIONS,
  RT_REGION_LOCKING,
  RT_COUNT
};

static const char *const rememberedToggleKeys[RT_COUNT] = {
    "bInfiniteHealth",  "bInfiniteWill",       "bHeroGodMode",
    "bHeroJump",        "bHeroSprint",         "bNoSlotsLimit",
    "bLandFishing",     "bNoRegionBounds",     "bCreatureDecay",
    "bNoBodyguardsLimit", "bHideAutoSave",     "bHideSheathed",
    "bStopLastGuardTier", "bMinimap",          "bDisplayHUD",
    "bEnemyGodMode",    "bParticles",          "bQuestRegions",
    "bRegionLocking"};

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

static void RememberToggle(int id, bool value) {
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
  }
  return false;
}

// Called when bRememberToggles gets turned on: the current state becomes the saved one.
static void RememberCurrentToggles() {
  for (int i = 0; i < RT_COUNT; i++) {
    bool value;
    if (GetToggle(i, value))
      RememberToggle(i, value);
  }
}

static void ApplyToggle(int id, bool value, CWorld *wrld) {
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
static std::vector<std::string> disabledQuestNames;
static CQuestManager *disabledQuestOwner = nullptr;
#endif

FableMenu &GetMenu() {
  if (!g_pMenu) {
    g_pMenu = new FableMenu();
  }
  return *g_pMenu;
}

// English strings are the defaults in the code, so English reads no file
class CLang {
public:
  void SetLanguage(const std::string &code) {
    m_code = code;
    m_name = "English";
    m_file.reset();
    // pick up edits of lang.ini made while the game runs
    CIniReader::ClearCache();
    if (code == "en")
      return;
    m_file.reset(new CIniReader((char *)GetLangIniName(code).c_str()));
    m_name = m_file->ReadString("Info", "name", code.c_str());
    if (!m_file->Exists())
      LogWarning("%s not found, strings stay in English",
                 GetLangIniName(code).c_str());
    LogInfo("Interface language %s (%s)", code.c_str(), m_name.c_str());
  }

  std::string ReadString(const char *section, const char *key,
                         const char *defaultValue) {
    if (!m_file)
      return defaultValue;
    return m_file->ReadString(section, key, defaultValue);
  }

  const std::string &Code() const { return m_code; }
  const std::string &Name() const { return m_name; }

private:
  std::string m_code;
  std::string m_name;
  std::unique_ptr<CIniReader> m_file;
};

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
std::vector<CThing *> FableMenu::m_vCreatedParticles;
std::vector<CThing *> FableMenu::m_vAttachedParticles;
bool FableMenu::ms_bSlowmotion = false;

static void ShowHelpMarker(const char *desc) {
  ImGui::TextDisabled("(?)");
  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
    ImGui::TextUnformatted(desc);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
}

static void ShowWarnMarker(const char *desc) {
  ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f), "(!)");
  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
    ImGui::TextUnformatted(desc);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
}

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
static bool PassFilterNoCase(const ImGuiTextFilter &filter, const char *text) {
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

struct Translation {
  std::string original;
  std::string translate;
  std::string note;
  std::string crash;
  std::string limited;
};

struct DictionaryInfo {
  std::string filename;
  std::map<std::string, Translation> &dictionary;
};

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

template <typename K, typename V>
std::pair<K, V> findValue(const std::map<K, V> &map, const std::string &value) {
  for (const auto &pair : map) {
    if (pair.second.original == value || pair.first == value) {
      return pair;
    }
  }
  return std::pair<K, V>();
}

template <typename K, typename V>
std::pair<K, V> getByKey(const std::map<K, V> &map, const K &key) {
  auto it = map.find(key);
  if (it != map.end()) {
    return *it;
  }
  return std::pair<K, V>();
}

std::pair<std::string, Translation>
getById(const std::map<std::string, Translation> &map, int id) {
  std::string key = std::to_string(id);
  auto it = map.find(key);
  if (it != map.end()) {
    return *it;
  }
  return std::pair<std::string, Translation>();
}

template <typename K, typename V>
bool isPairEmpty(const std::pair<K, V> &pair) {
  return pair.first.empty();
}


struct FableList {
    struct Node {
        Node* next;
        Node* prev;
        CThing* value;
    };
    Node* head;
    size_t size;
};

std::vector<CThing*> GetRegionThings(int type)
{
    std::vector<CThing*> result;
    CMainGameComponent* mgc = CMainGameComponent::Get();
    if (!mgc || !mgc->GetWorld()) return result;

    CThingSearchTools* search = mgc->GetWorld()->GetThingSearchTools();
    if (!search) return result;

    FableList* fableList = (FableList*)search->PeekTypeList(type);
    if (!fableList || !fableList->head) return result;

    FableList::Node* endNode = fableList->head;
    FableList::Node* currNode = endNode->next;

    int safetyCounter = 0;
    while (currNode != endNode && currNode != nullptr && safetyCounter < 10000) {
        if (currNode->value) {
            result.push_back(currNode->value);
        }
        currNode = currNode->next;
        safetyCounter++;
    }
    return result;
}

static bool IsDeadBody(const CThing* thing)
{
    const auto* bytes = reinterpret_cast<const unsigned char*>(thing);
    return IsVisibleDeadCreature(*reinterpret_cast<const uint32_t*>(bytes + 0x6c), bytes[0x91]);
}

static bool IsDeadOrBody(const CThing* thing)
{
    const auto* bytes = reinterpret_cast<const unsigned char*>(thing);
    return (bytes[0x91] & 1) != 0 || IsDeadBody(thing);
}

static std::vector<CThing*> GetRegionDeadCreatures(CThingSearchTools* search)
{
    std::vector<CThing*> result;
    if (!search) return result;
    auto* list = reinterpret_cast<FableList*>(search->PeekClassList());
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

    if (CMainGameComponent::Get()) {
      if (ImGui::BeginTabBar("##tabs")) {
        if (ImGui::BeginTabItem(
                GetLang().ReadString("Tabs", "tab_hero", "Hero").c_str())) {
          DrawHeroTab();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(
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
          GetLang().ReadString("Preload", "not_ready", "Not ready!").c_str());
  }
  ImGui::End();

  if (m_bSubmenuActive[SM_Settings])
    DrawSettings();

  if (m_bSubmenuActive[SM_Particle_List])
    DrawParticleList();

  if (m_bSubmenuActive[SM_Creature_List])
    DrawCreatureList();

  if (m_bSubmenuActive[SM_Object_List])
    DrawObjectList();
}

void FableMenu::Process() {
  if (m_bCustomCameraFOV) {
    Nop(0xA0BEE2, 3);
  } else {
    // 89 41 2C
    Patch<char>(0xA0BEE2, 0x89);
    Patch<char>(0xA0BEE2 + 1, 0x41);
    Patch<char>(0xA0BEE2 + 2, 0x2C);
  }

  if (ms_bChangeTime) {
    Nop(0x6BBA58, 3);
  } else {
    // D9 56 08
    Patch<char>(0x6BBA58, 0xD9);
    Patch<char>(0x6BBA58 + 1, 0x56);
    Patch<char>(0x6BBA58 + 2, 0x08);
  }

  if (m_bNoBodyGuardsLimit)
    Patch<char>(0xE60689 + 2, 0xFF);
  else
    Patch<char>(0xE60689 + 2, 2);

  if (m_bForceLoadRegion) {
    *(int *)NProgressDisplay::PProgressDisplay = 0;
  } else if (!*(int *)NProgressDisplay::PProgressDisplay) {
    CAProgressDisplay *progressDisplay = (CAProgressDisplay *)GameMalloc(179);
    NProgressDisplay::InitialiseProgressDisplay(progressDisplay);
    *(CAProgressDisplay **)NProgressDisplay::PProgressDisplay = progressDisplay;
  }

  // Disable fadeout
  Patch(0x4A411E, {(unsigned char)(m_bForceLoadRegion ? 0x74 : 0x75)});
  // RegionLoadScreenWasFadedOut
  Patch(0x4A415D, {(BYTE)m_bForceLoadRegion});
}

static void DrawCharacterModels(CThing *thing, bool hero) {
  const auto source = CharacterAppearance::BodyModel(thing);
  const auto models = FableBody::CompatibleModels(hero, source);
  if (!models.begin) {
    if (!hero)
      return;
    ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", "ap_model_unavailable",
        "No compatible body models for this character. Eyes are separate.").c_str());
    return;
  }

  const auto preview = CharacterAppearance::PreviewModel(thing);
  const auto label = GetLang().ReadString("Appearance", "ap_model", "Body ModelID");
  ImGui::BeginDisabled(CharacterAppearance::RequestBusy());
  if (ImGui::BeginCombo(label.c_str(), std::to_string(preview ? preview : source).c_str())) {
    for (auto model = models.begin; model != models.end; ++model) {
      const auto option = std::to_string(*model);
      if (ImGui::Selectable(option.c_str(), *model == (preview ? preview : source)))
        CharacterAppearance::RequestModel(thing, *model == source ? 0 : *model, hero);
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  ImGui::EndDisabled();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_model_help",
      "Select the original ModelID to restore it. Loading resets previews. Eyes, clothes and hairstyles may use separate meshes. Clothes can clip through a different body, and hair built into the mesh stays visible.").c_str());
}

static void DrawCustomModel(CThing *thing, int &model, bool item) {
  using CharacterAppearance::ModelResult;
  const auto source = item ? CharacterAppearance::ItemModel(thing)
                           : CharacterAppearance::BodyModel(thing);
  if (!source) {
    if (item)
      ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", "ap_item_model_unavailable",
          "Model replacement is unavailable for this object's rendering mode.").c_str());
    else
      ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", "ap_custom_model_unavailable",
          "Body replacement is unavailable for this NPC's rendering mode.").c_str());
    return;
  }

  const auto preview = CharacterAppearance::PreviewModel(thing);
  const auto status = CharacterAppearance::LastModelResult(thing);
  const bool busy = CharacterAppearance::RequestBusy();
  ImGui::Text(GetLang().ReadString("Appearance", "ap_custom_model_ids",
      "Original ModelID: %u. Current: %u.").c_str(), source, preview ? preview : source);
  ImGui::TextUnformatted(GetLang().ReadString("Appearance", "ap_custom_model",
      "Custom ModelID").c_str());
  ImGui::SameLine();
  if (item)
    ShowHelpMarker(GetLang().ReadString("Appearance", "ap_item_model_help",
        "Enter a mesh ID of the same type from the loaded model bank: static for most objects, skinned with the same bones for animated ones. Only the look changes; collision and the item itself stay the same. Loading or restoring the original ends the preview.").c_str());
  else
    ShowHelpMarker(GetLang().ReadString("Appearance", "ap_custom_model_help",
        "Enter a skinned mesh ID from the loaded model bank. The game checks the main mesh's bones. Loading or restoring the original ends the preview.").c_str());
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputInt("##CustomModel", &model, 0);
  ImGui::BeginDisabled(model <= 0 || busy);
  if (ImGui::Button(GetLang().ReadString("Appearance", "ap_custom_model_apply",
          "Preview##NpcModel").c_str())) {
    if (item)
      CharacterAppearance::RequestItemModel(thing, static_cast<unsigned int>(model), true);
    else
      CharacterAppearance::RequestModel(thing, static_cast<unsigned int>(model), false, true);
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(!preview || busy);
  if (ImGui::Button(GetLang().ReadString("Appearance", "ap_custom_model_reset",
          "Restore original##NpcModel").c_str())) {
    if (item)
      CharacterAppearance::RequestItemModel(thing, 0);
    else
      CharacterAppearance::RequestModel(thing, 0, false);
  }
  ImGui::EndDisabled();

  const char *key = nullptr;
  const char *message = nullptr;
  switch (status) {
  case ModelResult::Pending:
    key = "ap_custom_model_pending";
    message = "Checking model compatibility...";
    break;
  case ModelResult::Missing:
    key = "ap_custom_model_missing";
    message = "This ModelID is missing from the loaded model bank.";
    break;
  case ModelResult::NotAnimated:
    key = "ap_custom_model_not_animated";
    message = "A skinned body mesh is required.";
    break;
  case ModelResult::NotStatic:
    key = "ap_item_model_not_static";
    message = "A static mesh of the same type is required.";
    break;
  case ModelResult::Incompatible:
    key = "ap_custom_model_incompatible";
    message = "Bone names or hierarchy differ from the original mesh.";
    break;
  case ModelResult::Unavailable:
    key = "ap_custom_model_failed";
    message = "The game could not load the mesh or the NPC is unavailable.";
    break;
  default:
    break;
  }
  if (message)
    ImGui::TextWrapped("%s", GetLang().ReadString("Appearance", key, message).c_str());
}

static std::string WeaponModelName(const FableItems::ItemModel &model) {
  auto translated = findValue(weapons_dir, model.object);
  if (isPairEmpty(translated))
    translated = findValue(object_dir, model.object);
  return isPairEmpty(translated) ? model.object : translated.second.translate;
}

static void DrawHeroWeaponModels(CThing *hero) {
  CTCCarrying *carrying = (CTCCarrying *)hero->GetTC(TCI_CARRYING);
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!carrying || !defs)
    return;
  static const char *slotNames[] = {"CARRY_SLOT_PRIMARY_SHEATHE", "CARRY_SLOT_SECONDARY_SHEATHE",
                                    "CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND"};
  static int slots[4] = {-1, -1, -1, -1};
  static bool resolved = false;
  if (!resolved) {
    for (int i = 0; i < 4; ++i) {
      CCharString name((char *)slotNames[i]);
      slots[i] = defs->GetDefGlobalIndexFromName(&name);
    }
    resolved = true;
  }

  bool shown = false;
  const bool busy = CharacterAppearance::RequestBusy();
  for (int i = 0; i < 4; ++i) {
    CThing *weapon = slots[i] >= 0 ? carrying->GetThingInCarrySlot(slots[i]) : nullptr;
    bool animated = false;
    const auto source = weapon ? CharacterAppearance::ItemModel(weapon, &animated) : 0;
    const auto group = FableItems::WeaponModels(source);
    if (!group.begin || group.animated != animated)
      continue;
    shown = true;
    const auto preview = CharacterAppearance::PreviewModel(weapon);
    const auto current = group.Find(preview ? preview : source);
    const bool melee = group.begin == FableItems::meleeModels;
    const auto label = GetLang().ReadString("Appearance", melee ? "ap_weapon_melee" : "ap_weapon_ranged",
        melee ? "Melee weapon model" : "Ranged weapon model") + "##WeaponModel" + std::to_string(i);
    ImGui::BeginDisabled(busy);
    if (ImGui::BeginCombo(label.c_str(), current ? WeaponModelName(*current).c_str() : "")) {
      for (auto model = group.begin; model != group.end; ++model) {
        if (ImGui::Selectable(WeaponModelName(*model).c_str(), model == current))
          CharacterAppearance::RequestItemModel(weapon, model->id == source ? 0 : model->id);
      }
      ImGui::EndCombo();
    }
    ImGui::EndDisabled();
  }
  if (!shown)
    return;
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_weapon_help",
      "Changes only how the equipped weapon looks: damage, augments and the item stay the same. Select the weapon's own model to restore it. The preview belongs to this weapon until you load a game and is not saved.").c_str());
}

static void DrawHeroHair(CThing *hero) {
  if (!hero->GetTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS))
    return;
  const auto label = GetLang().ReadString("Appearance", "ap_hair", "Change hairstyle");
  ImGui::BeginDisabled(CharacterAppearance::RequestBusy());
  if (ImGui::BeginCombo(label.c_str(), label.c_str(), ImGuiComboFlags_NoPreview)) {
    for (const auto &style : giveStyleCards) {
      if (!style.hairKey)
        continue;
      const auto name = GetLang().ReadString("Appearance", style.hairKey, style.hairLabel);
      if (ImGui::Selectable(name.c_str()))
        CharacterAppearance::RequestHair(hero, style.model);
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  ImGui::EndDisabled();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_hair_help",
      "The haircut applies immediately and is kept when you save. Bald removes hair that the game adds as a hairstyle.").c_str());
}

void FableMenu::DrawHeroTab() {
  CPlayer *plr = CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
  if (plr) {
    CThing *t = plr->GetCharacterThing();
    CTCHeroStats *stats = (CTCHeroStats *)t->GetTC(TCI_HERO_STATS);
    CTCHeroMorph *morph = (CTCHeroMorph *)t->GetTC(TCI_APPEARANCE_MORPH);
    CTCHeroExperience *exp = (CTCHeroExperience *)t->GetTC(TCI_HERO_EXPERIENCE);
    CTCLook *look = (CTCLook *)t->GetTC(TCI_LOOK);
    CTCHero *hero = (CTCHero *)t->GetTC(TCI_HERO);
    CTCHaste *haste = (CTCHaste *)t->GetTC(TCI_HASTE);
    CTCPhysicsStandard *physics = (CTCPhysicsStandard *)t->GetTC(TCI_PHYSICS);
    CTCCarrying *carrying = (CTCCarrying *)t->GetTC(TCI_CARRYING);
    if (ImGui::CollapsingHeader(GetLang().ReadString("GiveAll", "title", "Give items").c_str())) {
      ImGui::TextWrapped("%s", GetLang().ReadString("GiveAll", "description",
          "Select a category or give everything. Inventory capacity is limited by the game.").c_str());
      const std::string categories[] = {
          GetLang().ReadString("GiveAll", "category_food", "Food and potions"),
          GetLang().ReadString("GiveAll", "category_melee", "Melee weapons"),
          GetLang().ReadString("GiveAll", "category_ranged", "Ranged weapons"),
          GetLang().ReadString("GiveAll", "category_feet", "Footwear"),
          GetLang().ReadString("GiveAll", "category_hands", "Gloves"),
          GetLang().ReadString("GiveAll", "category_head", "Headwear"),
          GetLang().ReadString("GiveAll", "category_legs", "Legwear"),
          GetLang().ReadString("GiveAll", "category_body", "Torso clothing"),
          GetLang().ReadString("GiveAll", "category_tools", "Tools and gifts"),
          GetLang().ReadString("GiveAll", "category_designs", "Books and designs"),
          GetLang().ReadString("GiveAll", "category_rare_melee", "Rare melee weapons"),
          GetLang().ReadString("GiveAll", "category_rare_ranged", "Rare ranged weapons"),
          GetLang().ReadString("GiveAll", "category_rare_clothes", "Rare clothing"),
          GetLang().ReadString("GiveAll", "category_rare_designs", "Rare designs"),
          GetLang().ReadString("GiveAll", "category_extra_food", "Other food and potions"),
          GetLang().ReadString("GiveAll", "category_extra_ranged", "Repeating crossbows"),
          GetLang().ReadString("GiveAll", "category_hobbe_melee", "Hobbe melee weapons"),
          GetLang().ReadString("GiveAll", "category_hobbe_ranged", "Hobbe ranged weapons"),
          GetLang().ReadString("GiveAll", "category_other_tools", "Other items"),
          GetLang().ReadString("GiveAll", "category_other_books", "Other books"),
          GetLang().ReadString("GiveAll", "category_other_melee", "Other melee weapons"),
          GetLang().ReadString("GiveAll", "category_other_ranged", "Other ranged weapons"),

          GetLang().ReadString("GiveAll", "category_augments", "Augmentations"),
          GetLang().ReadString("GiveAll", "category_all", "All categories"),
          GetLang().ReadString("GiveAll", "category_extra_general", "Other food"),

          GetLang().ReadString("GiveAll", "category_no_inventory", "Hair and beard styles"),
          GetLang().ReadString("GiveAll", "category_abilities", "Abilities"),
          GetLang().ReadString("GiveAll", "category_expressions", "Expressions"),
          GetLang().ReadString("GiveAll", "category_suits", "Clothing sets")};

      // 32 only selects the set list below, the real group is giveSuitGroupBase + set
      const int categoryGroups[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,24,25,26,29,30,31,32};
      static_assert(IM_ARRAYSIZE(categories) == IM_ARRAYSIZE(categoryGroups), "Give item groups must match labels");
      static int selectedGroup = 0;
      static int selectedSuit = 0;
      static bool dryRun = false;
      static bool expandSlots = true;
      int state = givePotionState.load();
      if (state == 1 || state == 2) ImGui::BeginDisabled();
      ImGui::Checkbox(GetLang().ReadString("GiveAll", "check_only", "Check compatibility without adding").c_str(), &dryRun);
      ImGui::Checkbox(GetLang().ReadString("GiveAll", "expand_test", "Temporarily expand inventory slots (test only)").c_str(), &expandSlots);
      if (expandSlots) ImGui::TextWrapped("%s", GetLang().ReadString("GiveAll", "expand_warning", "Test save only. Do not save: expanded slots may be lost on reload.").c_str());
      if (ImGui::BeginCombo("##give_category", categories[selectedGroup].c_str())) {
        for (int i = 0; i < IM_ARRAYSIZE(categories); ++i) {
          if (ImGui::Selectable(categories[i].c_str(), i == selectedGroup)) selectedGroup = i;
        }
        ImGui::EndCombo();
      }
      const bool suitMode = categoryGroups[selectedGroup] == 32;
      if (suitMode) {
        const std::string suitName = GetLang().ReadString("GiveAll", giveSuits[selectedSuit].key, giveSuits[selectedSuit].label);
        if (ImGui::BeginCombo("##give_suit", suitName.c_str())) {
          for (int i = 0; i < IM_ARRAYSIZE(giveSuits); ++i) {
            const std::string name = GetLang().ReadString("GiveAll", giveSuits[i].key, giveSuits[i].label);
            if (ImGui::Selectable(name.c_str(), i == selectedSuit)) selectedSuit = i;
          }
          ImGui::EndCombo();
        }
      }
      if (state == 1 || state == 2) ImGui::EndDisabled();
      const int group = suitMode ? giveSuitGroupBase + selectedSuit : categoryGroups[selectedGroup];
      int total = 0, added = 0, failed = 0, existing = 0, compatible = 0, skipped = 0, learned = 0, styles = 0;
      const bool showResult = state != 0 && givePotionGroups.load() == group;
      ImGui::BeginChild("##give_items", ImVec2(0, 220), true);
      for (int i = 0; i < IM_ARRAYSIZE(giveItems); ++i) {
        if (!MatchesGiveGroup(i, group)) continue;
        ++total;
        int result = showResult ? giveItemResults[i].load() : 0;
        if (result == 1) ++added;
        if (result == 2 || result == 7) ++failed;
        if (result == 4) ++existing;
        if (result == 3) ++compatible;
        if (result == 5 || result == 6) ++skipped;
        if (result == 8) ++learned;
        if (result == 9) ++styles;
        auto id = object_original_to_id.find(giveItems[i].name);
        auto item = id == object_original_to_id.end() ? object_dir.end() : object_dir.find(id->second);
        const char *display = item == object_dir.end() ? giveItems[i].name : item->second.translate.c_str();
        if (result) {
          const std::string status = result == 1
              ? GetLang().ReadString("GiveAll", "added", "Added")
              : result == 3 ? GetLang().ReadString("GiveAll", "compatible", "Category available")
              : result == 4 ? GetLang().ReadString("GiveAll", "existing", "Already present or limit reached")
              : result == 5 ? GetLang().ReadString("GiveAll", "special", "Not tested: special definition")
              : result == 6 ? GetLang().ReadString("GiveAll", "known_crash", "Not tested: known crash risk")
              : result == 7 ? GetLang().ReadString("GiveAll", "full", "No free slot or item limit reached")
              : result == 8 ? GetLang().ReadString("GiveAll", "learn_requested", "Learning requested")
              : result == 9 ? GetLang().ReadString("GiveAll", "style_available", "Style card available")
                            : GetLang().ReadString("GiveAll", "failed", "Not added");
          ImGui::BulletText("%s: %s", display, status.c_str());
        } else ImGui::BulletText("%s", display);
      }
      ImGui::EndChild();
      ImGui::Text("%s: %d / %d; %s: %d", GetLang().ReadString("GiveAll", "added", "Added").c_str(),
                  added, total, GetLang().ReadString("GiveAll", "failed", "Not added").c_str(), failed);
      if (styles) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "style_available", "Style card available").c_str(), styles);
      if (learned) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "learn_requested", "Learning requested").c_str(), learned);
      if (existing) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "existing", "Already present or limit reached").c_str(), existing);
      if (compatible) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "compatible", "Category available").c_str(), compatible);
      if (skipped) ImGui::Text("%s: %d", GetLang().ReadString("GiveAll", "skipped", "Not tested").c_str(), skipped);
      if (suitMode && showResult && state == 3 && !dryRun)
        ImGui::TextUnformatted(added + existing == total
            ? GetLang().ReadString("GiveAll", "suit_complete", "The whole set is in the inventory.").c_str()
            : GetLang().ReadString("GiveAll", "suit_incomplete", "Some parts of the set were not added.").c_str());
      if (state == 1 || state == 2) {
        ImGui::TextUnformatted(GetLang().ReadString("GiveAll", "in_progress", "Giving items...").c_str());
        if (ImGui::Button(GetLang().ReadString("GiveAll", "stop", "Stop").c_str())) giveItemCancel.store(true);
      } else {
        if (ImGui::Button(suitMode ? GetLang().ReadString("GiveAll", "suit_button", "Give selected set").c_str()
                                   : GetLang().ReadString("GiveAll", "button", "Give selected category").c_str()))
          ImGui::OpenPopup("##give_confirm");
      }
      if (ImGui::BeginPopupModal("##give_confirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const std::string confirmText = dryRun
            ? GetLang().ReadString("GiveAll", "confirm_check", "Check categories without adding items?")
            : GetLang().ReadString("GiveAll", "confirm", "Add the listed items and learn selected abilities and expressions?");
        ImGui::TextWrapped("%s", confirmText.c_str());
        if (ImGui::Button(GetLang().ReadString("GiveAll", "yes", "Give").c_str())) {
          for (auto &result : giveItemResults) result.store(0);
          giveItemCancel.store(false);
          givePotionHero.store(t);
          givePotionGroups.store(group);
          giveItemDryRun.store(dryRun);
          giveExpandSlots.store(expandSlots);
          givePotionState.store(1);
          ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(GetLang().ReadString("GiveAll", "cancel", "Cancel").c_str()))
          ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
      }
      if (state == 4)
        ImGui::TextUnformatted(GetLang().ReadString("GiveAll", "unavailable",
            "Stopped: hero, inventory or world unavailable, or cancelled.").c_str());
    }
    if (stats) {
      if (ImGui::CollapsingHeader(
              GetLang().ReadString("Data", "data_text", "Data").c_str())) {
        ImGui::InputFloat(
            GetLang().ReadString("Data", "data_health", "Health").c_str(),
            &t->m_fHealth);
        ImGui::InputFloat(
            GetLang()
                .ReadString("Data", "data_max_health", "Max. Health")
                .c_str(),
            &t->m_fMaxHealth);
        ImGui::InputInt(
            GetLang().ReadString("Data", "data_max_will", "Will").c_str(),
            &stats->m_nStamina, 0);
        ImGui::InputInt(
            GetLang().ReadString("Data", "data_max_will", "Max. Will").c_str(),
            &stats->m_nMaxStamina, 0);
        ImGui::InputInt(
            GetLang().ReadString("Data", "data_gold", "Gold").c_str(),
            &stats->m_nMoney);
        ImGui::InputFloat(
            GetLang().ReadString("Data", "data_age", "Age").c_str(),
            &stats->m_fAge);
        if (hero) {
          ImGui::Checkbox(
              GetLang()
                  .ReadString("Data", "data_can_use_weapons", "Can Use Weapons")
                  .c_str(),
              &hero->m_bCanUseWeapons);
          ImGui::Checkbox(
              GetLang()
                  .ReadString("Data", "data_can_use_will", "Can Use Will")
                  .c_str(),
              &hero->m_bCanUseWill);

          ImGui::Separator();
          ImGui::Text(GetLang()
                          .ReadString("Data", "data_renown_text", "Renown Data")
                          .c_str());
          ImGui::Separator();

          ImGui::InputInt(
              GetLang().ReadString("Data", "data_renown", "Renown").c_str(),
              &stats->m_nRenownTotal);
          if (ImGui::SliderInt(
                  GetLang()
                      .ReadString("Data", "data_renown_level", "Renown Level")
                      .c_str(),
                  &stats->m_nRenownLevel, 1, stats->m_nRenownMaxLevel)) {
            stats->CheckForNewExpressions();
          }
          ImGui::InputInt(GetLang()
                              .ReadString("Data", "data_renown_points",
                                          "Renown Points In Level")
                              .c_str(),
                          &stats->m_nRenownPointsInLevel);
          ImGui::InputInt(
              GetLang().ReadString("Data", "data_morality", "Morality").c_str(),
              &stats->m_nMorality);

          static int titleObjectID = 1220;
          const char *defPrefix = "OBJECT_HERO_TITLE";
          size_t prefixLen = strlen(defPrefix);

          ImGui::Separator();
          ImGui::Text(
              GetLang().ReadString("Data", "data_title", "Title").c_str());
          ImGui::Separator();
          ImGui::PushItemWidth(-FLT_MIN);

          std::string currentTitle = "Unknown";
          std::string translate = "Unknown";

          auto it = object_dir.find(std::to_string(titleObjectID));
          if (it != object_dir.end()) {
            currentTitle = it->second.original;
            translate = it->second.translate;
          }

          if (ImGui::BeginCombo("##title", translate.c_str())) {
            for (const auto &pair : object_dir) {
              const std::string &key = pair.first;
              const Translation &trans = pair.second;

              if (trans.original.find(defPrefix) == 0) {
                int id = std::stoi(key);
                bool is_selected = (titleObjectID == id);

                if (ImGui::Selectable(trans.translate.c_str(), is_selected)) {
                  titleObjectID = id;
                }
                if (is_selected) {
                  ImGui::SetItemDefaultFocus();
                }
              }
            }
            ImGui::EndCombo();
          }
          ImGui::PopItemWidth();

          if (ImGui::Button(
                  GetLang()
                      .ReadString("Data", "data_set_title", "Set Title")
                      .c_str(),
                  {-FLT_MIN, 0})) {
            CGameDefinitionManager *defManager =
                CGameDefinitionManager::GetDefinitionManager();
            CCharString titleDef((char *)(currentTitle.c_str()));

            Notifications->SetNotificationTime(2500);
            Notifications->PushNotification(
                (translate + " [" + currentTitle + "]").c_str());

            int titleDefIndex =
                defManager->GetDefGlobalIndexFromName(&titleDef);
            hero->SetTitle(titleDefIndex);
          }
        }
        if (exp) {
          ImGui::Separator();
          ImGui::Text(
              GetLang().ReadString("Exp", "exp_text", "Experience").c_str());
          ImGui::Separator();

          ImGui::InputInt(
              GetLang().ReadString("Exp", "exp_general", "General").c_str(),
              &exp->m_nGeneralExperience, 0);
          ImGui::InputInt(
              GetLang().ReadString("Exp", "exp_strength", "Strength").c_str(),
              &exp->m_pExperience[EXPERIENCE_STRENGTH], 0);
          ImGui::InputInt(
              GetLang().ReadString("Exp", "exp_will", "Will").c_str(),
              &exp->m_pExperience[EXPERIENCE_WILL], 0);
          ImGui::InputInt(
              GetLang().ReadString("Exp", "exp_skill", "Skill").c_str(),
              &exp->m_pExperience[EXPERIENCE_SKILL], 0);

          if (ImGui::Button(
                  GetLang()
                      .ReadString("Exp", "exp_learn_all", "Learn All Abilities")
                      .c_str())) {
            for (int i = 1; i < MAX_NUMBER_OF_HERO_ABILITIES; i++) {
              t->LearnAbility((EHeroAbility)i, 1, -1, 1);
            }
          }
          ImGui::SameLine();
          if (ImGui::Button(GetLang()
                                .ReadString("Exp", "exp_abilities_to_max",
                                            "Abilities To Max Level")
                                .c_str())) {
            CTCInventoryAbilities *abilities =
                (CTCInventoryAbilities *)t->GetTC(TCI_HERO_ABILITIES);

            if (abilities)
              abilities->ForceAllAbilitesToMaxLevel();
          }
          if (ImGui::Button(GetLang()
                                .ReadString("Exp", "exp_learn_all_expressions",
                                            "Learn All Expressions")
                                .c_str(),
                            {-FLT_MIN, 0})) {
            for (auto expression : expressionNames) {
              CCharString expressionName((char *)expression);
              t->LearnExpression(&expressionName, -1, 1);
            }
          }
        }
        if (stats) {
          ImGui::Separator();
          ImGui::Text(
              GetLang().ReadString("Stats", "stats_text", "Misc.").c_str());
          ImGui::Separator();

          ImGui::InputFloat(GetLang()
                                .ReadString("Stats", "stats_sound_radius_mult",
                                            "Sound Radius Multiplier")
                                .c_str(),
                            &stats->m_fSoundRadiusMultiplier);
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("Stats", "stats_sound_help",
              "Multiplies the hero's sound detection radius. Unusual values can affect how other characters notice the hero.").c_str());
          ImGui::InputFloat(GetLang()
                                .ReadString("Stats", "stats_visibility_mult",
                                            "Visibility Multiplier")
                                .c_str(),
                            &stats->m_fVisibilityMultiplier);
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("Stats", "stats_visibility_help",
              "Multiplies the hero's visibility to other characters. Unusual values can affect detection.").c_str());
          ImGui::InputFloat(GetLang()
                                .ReadString("Stats", "stats_chicken_throw",
                                            "Max Chicken Throw")
                                .c_str(),
                            &stats->m_fMaxChickenThrow);
          ImGui::Checkbox(GetLang()
                              .ReadString("Stats", "stats_has_scripted_sex",
                                          "Had Scripted Sex")
                              .c_str(),
                          &stats->m_bHadScriptedSex);
          ImGui::Checkbox(GetLang()
                              .ReadString("Stats", "stats_has_scripted_gay_sex",
                                          "Had Scripted Gay Sex")
                              .c_str(),
                          &stats->m_bHadScriptedGaySex);
        }
      }
    }
    if (ImGui::CollapsingHeader(
            GetLang().ReadString("Morph", "morph_text", "Morph").c_str())) {
      bool hide = hideSheathedWeapons.load(std::memory_order_relaxed);
      if (ImGui::Checkbox(GetLang().ReadString("Data", "data_hide_sheathed",
                                              "Hide sheathed weapons").c_str(),
                          &hide)) {
        ApplyToggle(RT_HIDE_SHEATHED, hide, nullptr);
        RememberToggle(RT_HIDE_SHEATHED, hideSheathedWeapons.load());
      }
      if (morph) {
        ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_strength", "Strength").c_str(),
            &morph->m_fStrength, 0.00f, 1.0f);
        ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_berserk", "Berserk").c_str(),
            &morph->m_fBerserk, 0.00f, 1.0f);
        ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_will", "Will").c_str(),
            &morph->m_fWill, 0.00f, 1.0f);
        ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_skill", "Skill").c_str(),
            &morph->m_fSkill, 0.00f, 1.0f);
        ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_age", "Age").c_str(),
            &morph->m_fAge, 0.00f, 1.0f);
        ImGui::SliderFloat(
            GetLang()
                .ReadString("Morph", "morph_alignment", "Alignment")
                .c_str(),
            &morph->m_fAlign, 0.00f, 1.0f);
        ImGui::SliderFloat(
            GetLang().ReadString("Morph", "morph_fatness", "Fatness").c_str(),
            &morph->m_fFat, 0.00f, 1.0f);

        ImGui::Checkbox(
            GetLang().ReadString("Morph", "morph_kid", "Kid").c_str(),
            &morph->m_bKid);
        if (ImGui::Button(
                GetLang().ReadString("Morph", "morph_update", "Update").c_str(),
                ImVec2(-FLT_MIN, 0)))
          morph->m_bUpdate = true;
        ShowHelpMarker(GetLang().ReadString("Morph", "morph_help",
            "These values change the hero's appearance. Press Update to refresh the model; extreme changes can look unexpected.").c_str());
      }
    }
    if (carrying) {
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Weapon", "weapon_text", "Weapon")
                  .c_str())) {
        CThing *thingPrimarySlot = carrying->GetThingInPrimarySlot();

        CTCObjectAugmentations *augObject =
            thingPrimarySlot && thingPrimarySlot->HasTC(TCI_WEAPON)
                ? (CTCObjectAugmentations *)thingPrimarySlot->GetTC(TCI_OBJECT_AUGMENTATIONS)
                : nullptr;

        if (augObject) {
          ImGui::Separator();
          ImGui::Text(
              GetLang()
                  .ReadString("Weapon", "weapon_augmentation", "Augmentations")
                  .c_str());
          ImGui::Separator();

          int numberOfSlots = augObject->GetNumberOfSlots();
          static int selectedAug = 0;

          std::vector<std::pair<std::string, std::string>> augList;
          for (const auto &pair : object_dir) {
            const std::string &key = pair.first;
            const Translation &trans = pair.second;

            if (key.find("AUGMENTATION") != std::string::npos ||
                trans.original.find("AUGMENTATION") != std::string::npos) {
              augList.push_back({key, trans.original});
            }
          }

          if (selectedAug >= (int)augList.size()) selectedAug = 0;

          ImGui::Text(GetLang()
                          .ReadString("Weapon", "weapon_dmg_multi",
                                      "Damage Multiplier: %f")
                          .c_str(),
                      augObject->GetDamageMultiplier());
          ImGui::Text(GetLang()
                          .ReadString("Weapon", "weapon_exp_multi",
                                      "Expirience Multiplier: %f")
                          .c_str(),
                      augObject->GetExperienceMultiplier());

          ImGui::BeginChild(
              GetLang()
                  .ReadString("Weapon", "weapon_aug_slots", "Augmention Slots")
                  .c_str(),
              {0, -ImGui::GetFrameHeightWithSpacing() + 200}, true);
          if (numberOfSlots == 0) {
            ImGui::LabelText("", GetLang()
                                     .ReadString("Weapon", "weapon_no_slots",
                                                 "No Slots Available")
                                     .c_str());
          } else {
            for (int i = 0; i < numberOfSlots; i++) {
              CWideString name;
              augObject->GetAugmentationNameInSlot(&name, i);

              // the game may leave the string without data
              wchar_t *wstr = name.unk ? name.GetWideStringData() : nullptr;
              std::string augName = wstr ? GetUTF8String(wstr) : "";

              std::string displayName = augName;

              auto it_id = object_original_to_id.find(augName);
              if (it_id != object_original_to_id.end()) {
                auto it_trans = object_dir.find(it_id->second);
                if (it_trans != object_dir.end())
                  displayName = it_trans->second.translate;
              }

              ImGui::LabelText("", "%s", displayName.c_str());

              ImGui::SameLine();
              ImGui::PushID(i);
              if (ImGui::Button(
                      GetLang()
                          .ReadString("Weapon", "weapon_btn_set", "Set")
                          .c_str())) {
                if (!augList.empty() && selectedAug < augList.size()) {
                  CCharString augDefName(
                      (char *)augList[selectedAug].second.c_str());
                  int augIndex = CGameDefinitionManager::GetDefinitionManager()
                                     ->GetDefGlobalIndexFromName(&augDefName);
                  augObject->AttachAugmentationToSlot(augIndex, i);
                }
              }
              ImGui::SameLine();
              if (ImGui::Button(
                      GetLang()
                          .ReadString("Weapon", "weapon_btn_clear", "Clear")
                          .c_str())) {
                augObject->RemoveAugmentationFromSlot(i);
              }
              ImGui::PopID();
            }
          }
          ImGui::EndChild();

          ImGui::LabelText("", GetLang()
                                   .ReadString("Weapon", "weapon_aug_name",
                                               "Augmentation Name")
                                   .c_str());
          ImGui::PushItemWidth(-FLT_MIN);

          if (ImGui::BeginCombo(
                  "##augmentation",
                  !augList.empty()
                      ? object_dir[augList[selectedAug].first].translate.c_str()
                      : "No augmentations")) {
            for (size_t n = 0; n < augList.size(); n++) {
              auto it = object_dir.find(augList[n].first);
              if (it == object_dir.end())
                continue;

              bool is_selected = (selectedAug == (int)n);
              if (ImGui::Selectable(it->second.translate.c_str(),
                                    is_selected)) {
                selectedAug = (int)n;
              }
              if (is_selected) {
                ImGui::SetItemDefaultFocus();
              }
            }
            ImGui::EndCombo();
          }

          ImGui::PopItemWidth();

          if (ImGui::Checkbox(GetLang()
                                  .ReadString("Weapon",
                                              "weapon_disable_slot_limit",
                                              "Disable Slots Limit")
                                  .c_str(),
                              &slotsLimit)) {
            SetSlotsLimitDisabled(slotsLimit);
            RememberToggle(RT_NO_SLOTS_LIMIT, slotsLimit);
          }
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("Weapon", "weapon_slot_limit_help",
              "Removes the game's slot limit before adding augmentation slots. Extra slots can affect weapon behavior; save before experimenting.").c_str());

          if (ImGui::Button(GetLang()
                                .ReadString("Weapon", "weapon_add_new_slot",
                                            "Add New Slot")
                                .c_str(),
                            {-FLT_MIN, 0})) {
            augObject->AddNewSlot();
          }
        } else {
          ImGui::Text(GetLang()
                          .ReadString("Weapon", "weapon_so_selected_weapon",
                                      "No selected weapon")
                          .c_str());
        }
      }
    }
    if (haste) {
      if (ImGui::CollapsingHeader(
              GetLang().ReadString("Haste", "haste_text", "Haste").c_str())) {
        static float combatSpeed = 1;
        ImGui::InputFloat(
            GetLang()
                .ReadString("Haste", "haste_adr_multi", "Adrenaline Multiplier")
                .c_str(),
            &combatSpeed);
        if (ImGui::Button(
                GetLang()
                    .ReadString("Haste", "haste_set_adr", "Set Adrenaline")
                    .c_str(),
                {-FLT_MIN, 0})) {
          haste->UnsetActionSpeedMultiplier(t);
          haste->SetActionSpeedMultiplier(t, combatSpeed);
        }
        ImGui::Separator();
        ImGui::Text(GetLang()
                        .ReadString("Haste", "haste_movement", "Movement")
                        .c_str());
        ImGui::Separator();

        const std::string movementNames[] = {
            GetLang().ReadString("Movement", "mov_slow", "Slow Walk"),
            GetLang().ReadString("Movement", "mov_walk", "Walk"),
            GetLang().ReadString("Movement", "mov_jog", "Jog"),
            GetLang().ReadString("Movement", "mov_run", "Run"),
            GetLang().ReadString("Movement", "mov_roll", "Roll")};

        for (int i = 0; i < TOTAL_MOVEMENT_TYPES - 1; i++) {
          float &speed = *(float *)((int)t + 0x18C + (i * sizeof(int)));

          ImGui::InputFloat(movementNames[i].c_str(), &speed);
        }

        static int movementType = -1;

        ImGui::Separator();
        ImGui::Text(GetLang()
                        .ReadString("Haste", "haste_move_type", "Movement Type")
                        .c_str());
        ImGui::Separator();

        ImGui::RadioButton(
            GetLang()
                .ReadString("Haste", "haste_move_type_default", "Default")
                .c_str(),
            &movementType, DEFAULT_MOVEMENT);
        ImGui::SameLine();
        ImGui::RadioButton(
            GetLang()
                .ReadString("Haste", "haste_move_type_walk", "Walk Movement")
                .c_str(),
            &movementType, WALK_MOVEMENT);
        ImGui::SameLine();
        ImGui::RadioButton(
            GetLang()
                .ReadString("Haste", "haste_move_type_jog", "Jog Movement")
                .c_str(),
            &movementType, JOG_MOVEMENT);
        ImGui::SameLine();
        ImGui::RadioButton(
            GetLang()
                .ReadString("Haste", "haste_move_type_run", "Run Movement")
                .c_str(),
            &movementType, RUN_MOVEMENT);

        Memory::VP::Patch(0x6AB514,
                          {0xB8, (movementType != DEFAULT_MOVEMENT
                                      ? (unsigned char)movementType
                                      : (unsigned char)JOG_MOVEMENT)});
        Memory::VP::Patch(0x6AB5BC,
                          {0xB8, (movementType != DEFAULT_MOVEMENT
                                      ? (unsigned char)movementType
                                      : (unsigned char)RUN_MOVEMENT)});
      }
    }
    if (ImGui::CollapsingHeader(
            GetLang()
                .ReadString("Spell", "spell_text", "Spell Data")
                .c_str())) {
      int &curSummonCreature = *(int *)(0x138306C);
      ImGui::TextWrapped(GetLang()
                             .ReadString("Spell", "spell_current",
                                         "Current Summon Creature ID")
                             .c_str());
      ImGui::SameLine();
      ShowHelpMarker(GetLang()
                         .ReadString("Spell", "spell_help",
                                     "You can get desired creature ID from "
                                     "World->Cretures section.")
                         .c_str());
      ImGui::PushItemWidth(-FLT_MIN);
      ImGui::InputInt("##creaturesumid", &curSummonCreature);
      ImGui::PopItemWidth();
      ImGui::Separator();
    }
    if (ImGui::CollapsingHeader(
            GetLang().ReadString("Input", "input_text", "Input").c_str())) {
      ImGui::TextWrapped(
          GetLang().ReadString("Input", "input_help", "").c_str());
      if (ImGui::Button(
              GetLang().ReadString("Input", "input_disable", "Disable").c_str(),
              {-FLT_MIN, 0})) {
        if (plr)
          plr->DisableInput();
      }
      if (ImGui::Button(
              GetLang().ReadString("Input", "input_enable", "Enable").c_str(),
              {-FLT_MIN, 0})) {
        if (plr)
          plr->EnableInput();
      }
      ShowHelpMarker(GetLang().ReadString("Input", "input_toggle_help",
          "Disable blocks player input; use Enable to restore it. Keep the menu accessible before disabling input.").c_str());
    }
    if (ImGui::CollapsingHeader(
            GetLang()
                .ReadString("Appearance", "ap_text", "Appearance")
                .c_str())) {
      DrawCharacterModels(t, true);
      DrawHeroHair(t);
      DrawHeroWeaponModels(t);
      DrawAppearanceCollapse(t);
    }
    if (physics) {
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Physics", "phys_text", "Physics")
                  .c_str())) {
        DrawPhysicsCollapse(t);
        bool isGravityEnabled = physics->IsGravityEnabled();
        if (ImGui::Checkbox(GetLang()
                                .ReadString("Physics", "phys_enable_gravity",
                                            "Enable Gravity")
                                .c_str(),
                            &isGravityEnabled))
          physics->EnableGravity(isGravityEnabled);
        ImGui::Checkbox(GetLang()
                            .ReadString("Physics", "phys_enable_collision",
                                        "Enable Player Collision")
                            .c_str(),
                        &NGlobalConsole::EnableHeroThingCollision);
      }
    }
  }
}

void FableMenu::DrawPlayerTab() {
  CThing *t = CMainGameComponent::Get()
                  ->GetPlayerManager()
                  ->GetMainPlayer()
                  ->GetCharacterThing();
  if (!t)
    return;
  CPlayer *plr = CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();

#ifdef _DEBUG
  ImGui::SetWindowFontScale(0.85f);
  ImGui::Text(GetLang()
                  .ReadString("Player", "player_number", "Player Number: %d")
                  .c_str(),
              plr->m_dNumber);
  ImGui::SameLine();
  ImGui::Text(
      GetLang()
          .ReadString("Player", "player_current_mode", "Current Mode: %d")
          .c_str(),
      plr->GetCurrentMode());
  ImGui::SetWindowFontScale(1.0f);
  ImGui::Separator();
#endif

  if (ImGui::CollapsingHeader(
          GetLang().ReadString("Player", "player_modes", "Modes").c_str())) {
    std::list<enum EPlayerMode> playerModes = plr->m_lPlayerModes;
    int removeID = 0;

    ImGui::BeginChild("#mlist", {0, -ImGui::GetFrameHeightWithSpacing() - 200},
                      true);
    for (EPlayerMode mode : playerModes) {
      auto result = findValue(player_modes_dir, szPlayerModeNames[mode]);
      std::string displayText =
          result.second.translate; //  + " (" + result.second.original + ")";
      ImGui::LabelText("", displayText.c_str());

      if (playerModes.size() > 1) {
        ImGui::SameLine();
        ImGui::PushID(removeID);
        if (ImGui::Button(
                GetLang()
                    .ReadString("Player", "player_button_remove", "Remove")
                    .c_str())) {
          plr->RemoveMode(mode);
        }
        ImGui::PopID();
        removeID++;
      }
    }
    ImGui::EndChild();
    static int modeID = 0;

    if (ImGui::BeginCombo(
            GetLang()
                .ReadString("Player", "player_mode_name", "Mode Name")
                .c_str(),
            getById(player_modes_dir, modeID).second.translate.c_str())) {
      for (auto &pair : player_modes_dir) {
        const std::string key = pair.first;
        int intKey = std::stoi(key);
        const std::string display_text =
            pair.second.translate; // + " [" + pair.second.original + "]";
        bool is_selected = (modeID == intKey);
        if (ImGui::Selectable(display_text.c_str(), is_selected)) {
          modeID = intKey;
        }
        if (is_selected) {
          ImGui::SetItemDefaultFocus();
        }
      }
      ImGui::EndCombo();
    }

    if (ImGui::Button(
            GetLang()
                .ReadString("Player", "player_button_add_mode", "Add Mode")
                .c_str(),
            {-FLT_MIN, 0})) {
      plr->AddMode((EPlayerMode)modeID, 0);
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Player", "player_modes_help",
        "Adds the selected player mode. Modes control player state; adding or removing the wrong mode may disrupt controls or game progress.").c_str());
    ImGui::Separator();

    static bool aggressiveMode;

    if (ImGui::Checkbox(GetLang()
                            .ReadString("Player", "player_aggressive_mode",
                                        "Aggressive Mode")
                            .c_str(),
                        &aggressiveMode)) {
      if (!FGlobals::GUsePassiveAggressiveMode) {
        FGlobals::GUsePassiveAggressiveMode = 1;
      }

      plr->SetAgressiveMode(aggressiveMode);
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Player", "player_aggressive_help",
        "Switches the player's passive/aggressive mode. This may change how the hero interacts with others.").c_str());
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Player", "player_actions", "Actions")
              .c_str())) {
    DrawActionsCollapse(plr->GetCharacterThing());
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Player", "player_character", "Character")
              .c_str())) {
    static bool manualInput = false;
    static bool uninitPlayerCharacter = true;
    static bool playerCharacterDefinitionError = false;
    static int characterID = 0;
    static char selectedPlayerDefManually[256];

    if (playerCharacterDefinitionError) {
      ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f),
                         GetLang()
                             .ReadString("Player", "player_invalid_character",
                                         "Invalid character definition")
                             .c_str());
    }

    static const char *playerCharacterDefs[] = {
        "CREATURE_HERO", "CREATURE_HERO_BALVERINE", "CREATURE_HERO_TRAINING",
        "CREATURE_HERO_CHILD"};

    if (!manualInput) {
      std::string currentDisplay = playerCharacterDefs[characterID];
      auto result = findValue(crt_dir, playerCharacterDefs[characterID]);
      if (!isPairEmpty(result)) {
        currentDisplay = result.second.translate;
      }

      if (ImGui::BeginCombo(GetLang()
                                .ReadString("Player",
                                            "player_character_definition",
                                            "Character Definition")
                                .c_str(),
                            currentDisplay.c_str())) {
        for (int n = 0; n < IM_ARRAYSIZE(playerCharacterDefs); n++) {
          std::string displayText = playerCharacterDefs[n];
          auto result2 = findValue(crt_dir, playerCharacterDefs[n]);
          if (!isPairEmpty(result2)) {
            displayText = result2.second.translate;
          }

          bool is_selected = (characterID == n);
          if (ImGui::Selectable(displayText.c_str(), is_selected))
            characterID = n;
          if (is_selected)
            ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      }
    } else {
      ImGui::InputText(GetLang()
                           .ReadString("Player", "player_character_definition",
                                       "Character Definition")
                           .c_str(),
                       selectedPlayerDefManually,
                       sizeof(selectedPlayerDefManually));
    }

    ImGui::Checkbox(GetLang()
                        .ReadString("Player", "player_manual_input",
                                    "Manual Input##plrmode")
                        .c_str(),
                    &manualInput);
    ImGui::SameLine();
    ShowWarnMarker(
        GetLang()
            .ReadString("Player", "player_warn_marker",
                        "Defintion has to be compatible with the hero.")
            .c_str());
    ImGui::SameLine();
    ImGui::Checkbox(
        GetLang()
            .ReadString("Player", "player_uninit_character", "Uninit Character")
            .c_str(),
        &uninitPlayerCharacter);
    ImGui::InputFloat3(
        GetLang()
            .ReadString("Player", "player_respawn_position", "Repawn Position")
            .c_str(),
        &FGlobals::GOverridePlayerStartPos->X);
    if (ImGui::Button(GetLang()
                          .ReadString("Player", "player_get_position",
                                      "Get Player Position")
                          .c_str())) {
      *FGlobals::GOverridePlayerStartPos =
          *plr->GetCharacterThing()->GetPosition();
    }
    if (ImGui::Button(
            GetLang()
                .ReadString("Player", "player_button_respawn", "Respawn Hero")
                .c_str(),
            {-FLT_MIN, 0})) {
      if (!FGlobals::GOverridePlayerStartPosFromConsole) {
        FGlobals::GOverridePlayerStartPosFromConsole = 1;
      }

      FGlobals::GUseRubbishMovementMethod = characterID != 1;

      CCharString defName(manualInput
                              ? selectedPlayerDefManually
                              : (char *)playerCharacterDefs[characterID]);

      if (!CGameDefinitionManager::GetDefinitionManager()
               ->GetDefGlobalIndexFromName(&defName)) {
        playerCharacterDefinitionError = true;
        return;
      } else {
        playerCharacterDefinitionError = false;
      }

      if (uninitPlayerCharacter) {
        plr->UninitCharacter();
      }

      Patch(0x48A0A6, {{(unsigned char)((BYTE)!uninitPlayerCharacter + 0x74)}});

      plr->InitCharacterAs(&defName);
      plr->AddMode(PLAYER_MODE_VIEW_HERO, 0);
      plr->RemoveMode(PLAYER_MODE_VIEW_HERO);
    }
  }
}

static void DrawGuardRespawns(CTCVillage *village) {
  static int nameTypes[8] = {};
  static std::string names[8];

  ImGui::Separator();
  ImGui::TextUnformatted(GetLang()
                             .ReadString("Village", "village_guard_respawn",
                                         "Guard reinforcements")
                             .c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("Village", "village_guard_respawn_help",
                                 "Killed guards come back as the next guard "
                                 "type of the list once the village has "
                                 "spawned the given number of the previous "
                                 "ones. The last type has no limit.")
                     .c_str());

  CGuardRespawns respawns;
  if (!village->GetGuardRespawns(&respawns)) {
    ImGui::TextDisabled("%s", GetLang()
                                  .ReadString("Village", "village_guard_none",
                                              "No guard reinforcements")
                                  .c_str());
    return;
  }

  int count = village->GetGuardRespawnCount();
  int tier = GuardTierFromCount(respawns.quantities, respawns.tiers, count);
  ImGui::Text("%s: %d", GetLang()
                            .ReadString("Village", "village_guard_spawned",
                                        "Guards spawned")
                            .c_str(),
              count);

  if (respawns.tiers > 1) {
    int level = tier + 1;
    if (ImGui::SliderInt(GetLang()
                             .ReadString("Village", "village_guard_level",
                                         "Guard level")
                             .c_str(),
                         &level, 1, respawns.tiers))
      village->SetGuardRespawnCount(GuardCountForTier(
          respawns.quantities, respawns.tiers, level - 1));
  }

  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  for (int i = 0; i < respawns.tiers; i++) {
    if (names[i].empty() || nameTypes[i] != respawns.types[i]) {
      names[i].clear();
      if (defs) {
        CDefString defName;
        CCharString text;
        defs->GetDefNameFromGlobalIndex(&defName, respawns.types[i]);
        CDefString::GetString(&text, defName.tablePos);
        if (text.GetStringData())
          names[i] = text.GetStringData();
      }
      nameTypes[i] = respawns.types[i];
    }

    ImGui::PushID(i);
    if (i + 1 < respawns.tiers) {
      int quantity = respawns.quantities[i];
      char label[128];
      snprintf(label, sizeof(label), "%d. %s", i + 1, names[i].c_str());
      if (ImGui::InputInt(label, &quantity)) {
        quantity = (std::min)((std::max)(quantity, 1), 10000);
        village->SetGuardRespawnQuantity(i, quantity);
      }
    } else {
      ImGui::Text("%d. %s (%s)", i + 1, names[i].c_str(),
                  GetLang()
                      .ReadString("Village", "village_guard_endless",
                                  "no limit")
                      .c_str());
    }
    ImGui::PopID();
  }

  bool stop = stopLastGuardTier.load(std::memory_order_relaxed);
  if (ImGui::Checkbox(GetLang()
                          .ReadString("Village", "village_guard_stop_last",
                                      "No reinforcements on the last level")
                          .c_str(),
                      &stop)) {
    ApplyToggle(RT_STOP_LAST_GUARD_TIER, stop, nullptr);
    RememberToggle(RT_STOP_LAST_GUARD_TIER, stopLastGuardTier.load());
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("Village", "village_guard_stop_last_help",
                                 "Guards killed after the village reaches the "
                                 "last level stay dead. Works in every "
                                 "village while enabled.")
                     .c_str());
}

void FableMenu::DrawCreaturesTab()
{
    CMainGameComponent* mgc = CMainGameComponent::Get();
    if (!mgc || !mgc->GetWorld()) return;

    CPlayer* plr = mgc->GetPlayerManager()->GetMainPlayer();
    CThing* playerCharacter = plr ? plr->GetCharacterThing() : nullptr;

    std::vector<CThing*> regionCreatures = GetRegionThings(1);

  static char creatureName[512] = {};
  static char creatureNote[512] = {};
  static CVector creaturePosition = {};
  static int creatureId;
  static int creatureCount = 1;
  static bool advanced;
  static bool playerFollower;

  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Creatures", "creature_text", "Creature Spawner")
              .c_str())) {
    ImGui::TextWrapped(GetLang()
                           .ReadString("Creatures", "creature_position",
                                       "Spawn Position (X | Y | Z)")
                           .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::InputFloat3("", &creaturePosition.X);
    ImGui::PopItemWidth();

    if (ImGui::Button(GetLang()
                          .ReadString("Creatures", "creature_get_position",
                                      "Get Player Position")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      if (plr)
        creaturePosition = *playerCharacter->GetPosition();
    }

    ImGui::Checkbox(GetLang()
                        .ReadString("Creatures", "creature_advanced_settings",
                                    "Advanced Settings")
                        .c_str(),
                    &advanced);
    if (advanced) {
      ImGui::Separator();
      ImGui::InputInt(GetLang()
                          .ReadString("Creatures", "creature_owner_id",
                                      "Owner ID##creatures")
                          .c_str(),
                      &creatureId);

      ImGui::TextWrapped(
          GetLang()
              .ReadString("Creatures", "creature_faction", "Faction")
              .c_str());
      ImGui::PushItemWidth(-FLT_MIN);

      static int selectedFactionIndex = 0;
      std::vector<std::string> factionOriginalList;
      std::vector<std::string> factionTranslateList;

      for (const auto &pair : factions_dir) {
        factionOriginalList.push_back(pair.first);
        factionTranslateList.push_back(pair.second.translate);
      }

      std::string currentDisplay;
      for (size_t i = 0; i < factionOriginalList.size(); i++) {
        if (factionOriginalList[i] == szFactionName) {
          currentDisplay = factionTranslateList[i];
          selectedFactionIndex = i;
          break;
        }
      }
      if (currentDisplay.empty() && !factionOriginalList.empty()) {
        currentDisplay = factionTranslateList[0];
        strcpy_s(szFactionName, sizeof(szFactionName),
                 factionOriginalList[0].c_str());
        selectedFactionIndex = 0;
      }

      if (ImGui::BeginCombo("##faclist", currentDisplay.c_str())) {
        for (size_t n = 0; n < factionOriginalList.size(); n++) {
          bool is_selected = (szFactionName == factionOriginalList[n]);
          if (ImGui::Selectable(factionTranslateList[n].c_str(), is_selected)) {
            strcpy_s(szFactionName, sizeof(szFactionName),
                     factionOriginalList[n].c_str());
            selectedFactionIndex = n;
          }
          if (is_selected)
            ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      }
      ImGui::PopItemWidth();
      ImGui::Checkbox(GetLang()
                          .ReadString("Creatures", "creature_as_follower",
                                      "Create as player follower")
                          .c_str(),
                      &playerFollower);
      ImGui::SameLine();
      ShowHelpMarker(
          GetLang()
              .ReadString("Creating", "cr_as_follower_help",
                          "Creature will follow and defend player, this only "
                          "works with some creatures (usually those that are "
                          "simple enough, eg. swords or spirits)")
              .c_str());
      ImGui::Separator();
    }
    ImGui::Text(GetLang()
                    .ReadString("Creatures", "creature_name", "Creature Name")
                    .c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang()
                       .ReadString("Creatures", "create_help_list",
                                   "Creature list is available in Help menu.")
                       .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::InputText("##creature", creatureName, sizeof(creatureName));

    ImGui::PopItemWidth();

    if (ButtonAutoSize(GetLang()
                           .ReadString("Creatures", "create_paste", "Paste")
                           .c_str())) {
      std::string clip = GetClipboardText();
      strcpy_s(creatureName, sizeof(creatureName), clip.c_str());

      CGameDefinitionManager *defManager =
          CGameDefinitionManager::GetDefinitionManager();
      CCharString ccsCreatureName((char *)creatureName);
      creatureId = defManager->GetDefGlobalIndexFromName(&ccsCreatureName);
    }
    ImGui::SameLine();
    if (ButtonAutoSize(GetLang()
                           .ReadString("Creatures", "creature_get_id", "Get ID")
                           .c_str())) {
      CGameDefinitionManager *defManager =
          CGameDefinitionManager::GetDefinitionManager();
      CCharString ccsCreatureName((char *)creatureName);
      creatureId = defManager->GetDefGlobalIndexFromName(&ccsCreatureName);
    }

    ImGui::InputInt(
        GetLang().ReadString("Creatures", "creature_id", "Creature ID").c_str(),
        &creatureId);
    if (creatureId <= 0)
      ImGui::TextWrapped(GetLang()
                             .ReadString("Creatures", "creature_invalid_id",
                                         "Invalid creature ID!")
                             .c_str());
    else {
      ImGui::InputInt(
          GetLang().ReadString("Creatures", "creature_count", "Count").c_str(),
          &creatureCount);

      if (getById(crt_dir, creatureId).second.crash == "1") {
        ImGui::TextColored(
            ImVec4(1.f, 0.3f, 0.3f, 1.f),
            GetLang()
                .ReadString(
                    "Creatures", "creature_crash_warning",
                    "This creature is known to cause crashes when spawned!")
                .c_str());
      }

      if (ImGui::Button(
              GetLang()
                  .ReadString("Creatures", "creature_spawn", "Spawn Creature")
                  .c_str(),
              {-FLT_MIN, 0})) {
        LogDebug("Spawning creature %d x%d", creatureId, creatureCount);
        if (getById(crt_dir, creatureId).second.crash == "1")
          LogWarning("Creature %d is marked as crashing the game", creatureId);
        for (int i = 1; i <= creatureCount; i++) {
          CThing *creature = CreateCreature(creatureId, &creaturePosition, 0);
          if (creature && advanced) {
            if (plr) {
              if (!creature->HasTC(TCI_ENEMY)) {
                CCharString enemyTC((char *)"CTCEnemy");
                creature->AddTC(&enemyTC, 0, 0);
              }
              CTCEnemy *enemy = (CTCEnemy *)creature->GetTC(TCI_ENEMY);
              CCharString faction(szFactionName);
              enemy->SetFaction(&faction);

              if (playerFollower) {
                CIntelligentPointer ptr(creature);

                CTCRegionFollower *rf =
                    (CTCRegionFollower *)plr->GetCharacterThing()->GetTC(
                        TCI_REGION_FOLLOWER);
                rf->AddFollower(*ptr);

                CTCFollowed *pf =
                    (CTCFollowed *)plr->GetCharacterThing()->GetTC(
                        TCI_FOLLOWED);
                enemy->AddAlly(plr->GetCharacterThing());
                pf->AddFollower(*ptr, 1);

                CCharString brainName((char *)"BRAIN_FOLLOW_PLAYER");
                CGameDefinitionManager *defManager =
                    CGameDefinitionManager::GetDefinitionManager();
                int brainIndex =
                    defManager->GetDefGlobalIndexFromName(&brainName);
                int result[1];
                result[0] = 0;
                defManager->GetOpinionPersonalitDef(brainIndex, result);
                creature->SetNewBrain(result[0]);
              } else {
                if (strcmp(szFactionName, "FACTION_HERO") == 0)
                  enemy->AddAlly(plr->GetCharacterThing());
              }
            }
          }
        }
      }
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Creatures", "creature_region", "Region Creatures")
              .c_str())) {
    static std::vector<CThing *> filteredCreatures;
    static std::vector<CreatureDataWindow> creatureDataWindows;
    static bool displayCreatureFilterOptions;
    static int filteredType = -1;

    CThingSearchTools* search = mgc->GetWorld()->GetThingSearchTools();
    for (CThing* body : GetRegionDeadCreatures(search)) {
      if (std::find(regionCreatures.begin(), regionCreatures.end(), body) == regionCreatures.end())
        regionCreatures.push_back(body);
    }
    std::vector<CThing*>* creatureList = nullptr;
    filteredCreatures.clear();

    size_t creaturesInLocation = regionCreatures.size();
    ImGui::Text(GetLang().ReadString("Creatures", "creature_in_region", "Creatures In Location: %d").c_str(), creaturesInLocation);
    ImGui::Separator();

    if (!displayCreatureFilterOptions || filteredType == -1)
    {
        creatureList = &regionCreatures;
    }
    else
    {
        for (CThing* t : regionCreatures) {
        if (IsDeadOrBody(t)) continue;
        switch (filteredType) {
        case 0:
          if (t->GetCreatureType() == NOT_HUMAN)
            filteredCreatures.push_back(t);
          break;
        case 1:
          if (t->GetCreatureType() == HUMAN_CHILD)
            filteredCreatures.push_back(t);
          break;
        case 2:
          if (t->GetCreatureType() == HUMAN_ADULT)
            filteredCreatures.push_back(t);
          break;
        case 3:
          if (t->GetCreatureType() == HUMAN_ELDERLY)
            filteredCreatures.push_back(t);
          break;
        case 4:
          if (t->HasTC(TCI_BANDIT))
            filteredCreatures.push_back(t);
          break;
        case 5:
          if (t->HasTC(TCI_GUARD))
            filteredCreatures.push_back(t);
          break;
        case 6:
          if (t->HasTC(TCI_SHOP_KEEPER))
            filteredCreatures.push_back(t);
          break;
        case 7:
          if (t->HasTC(TCI_HERO))
            filteredCreatures.push_back(t);
          break;
        default:
          break;
        }
      }
      creatureList = &filteredCreatures;
    }

    ImGui::Checkbox(
        GetLang()
            .ReadString("CreatureFilter", "filter", "Creature Filter")
            .c_str(),
        &displayCreatureFilterOptions);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("CreatureFilter", "filter_scope_help",
        "Filters the current location's creature list. Kill All and Teleport All use the displayed list; with All selected they affect all living creatures in that list. Important characters may be included.").c_str());
    if (displayCreatureFilterOptions) {
      ImGui::RadioButton(
          GetLang().ReadString("CreatureFilter", "filter_all", "All").c_str(),
          &filteredType, -1);
      ImGui::SameLine();
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_not_humans", "Not Humans")
              .c_str(),
          &filteredType, 0);
      ImGui::SameLine();
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_children", "Children")
              .c_str(),
          &filteredType, 1);
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_adults", "Adults")
              .c_str(),
          &filteredType, 2);
      ImGui::SameLine();
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_elderly", "Elderly")
              .c_str(),
          &filteredType, 3);
      ImGui::SameLine();
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_bandits", "Bandits")
              .c_str(),
          &filteredType, 4);
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_guards", "Guards")
              .c_str(),
          &filteredType, 5);
      ImGui::SameLine();
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_traders", "Traders")
              .c_str(),
          &filteredType, 6);
      ImGui::SameLine();
      ImGui::RadioButton(
          GetLang()
              .ReadString("CreatureFilter", "filter_heroes", "Heroes")
              .c_str(),
          &filteredType, 7);
    }

    size_t creatureNumber = creatureList ? creatureList->size() : 0;
    creatureDataWindows.resize(creatureNumber);

    if (ImGui::Button(
            GetLang()
                .ReadString("CreatureFilter", "filter_kill_all", "Kill All")
                .c_str())) {
      for (auto creature : *creatureList) {
        if (!IsDeadOrBody(creature))
          creature->Kill(true);
      }
    }
    ImGui::SameLine();
    if (ImGui::Button(GetLang()
                          .ReadString("CreatureFilter", "filter_teleport_all",
                                      "Teleport All")
                          .c_str())) {
      for (auto creature : *creatureList) {
        if (IsDeadOrBody(creature) || !playerCharacter) continue;
        CTCPhysicsStandard *physics =
            (CTCPhysicsStandard *)creature->GetTC(TCI_PHYSICS);
        if (physics) physics->SetPosition(playerCharacter->GetPosition());
      }
    }

    if (creatureNumber != 0) {
      int i = 0;
      ImGui::BeginChild("##regionCreatureList",
                        {0, -ImGui::GetFrameHeightWithSpacing() + 400}, true);
      for (CThing *creature : *creatureList) {
        CDefString defName;
        CallMethod<0x4C7CC0, CThing*, CDefString*>(creature, &defName);
        CCharString buffer;
        CDefString::GetString(&buffer, defName.tablePos);
        const char *charDefName = buffer.unk ? buffer.GetStringData() : nullptr;
        if (!charDefName) charDefName = "Unknown";

        const char *thingName;

        auto trnslate = findValue(crt_dir, charDefName);
        if (!isPairEmpty(trnslate)) {
          thingName = trnslate.second.translate.c_str();
        } else {
          thingName = (const char *)charDefName;
          ;
        }

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.15f, 0.75f, 0.35f, 1.0f));
        ImGui::PushItemWidth(420.f);
        const bool dead = IsDeadOrBody(creature);
        if (dead) {
          ImGui::LabelText("", "%s (%s)", thingName,
                           GetLang().ReadString("CreatureFilter", "filter_dead", "Dead").c_str());
        } else {
          ImGui::LabelText("", "%s", thingName);
        }
        ImGui::PopStyleColor();
        ImGui::PopItemWidth();
        auto &window = creatureDataWindows[i];
        if (window.creature != creature) {
          window = {creature, false};
        }
        if (dead) {
          window.isOpen = false;
          ++i;
          continue;
        }
        ImGui::SameLine();
        ImGui::PushID(i);
        if (ImGui::Button(GetLang()
                              .ReadString("CreatureFilter", "filter_open_data",
                                          "Open Data")
                              .c_str())) {
          window.isOpen = !window.isOpen;
        }
        ImGui::PopID();

        char windowTitle[256];
        snprintf(windowTitle, sizeof(windowTitle), "%s##%d", thingName, i);

        if (window.isOpen) {
          DrawCreatureData(windowTitle, window);
        }
        i++;
      }
      ImGui::EndChild();
    } else {
      ImGui::Separator();
      ImGui::TextColored({1.f, 0.3f, 0.3f, 1.f},
                         GetLang()
                             .ReadString("CreatureFilter",
                                         "filter_no_creatures",
                                         "No creatures to display")
                             .c_str());
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Village", "village_text", "Village Data")
              .c_str())) {
    CTCVillage *village = CMainGameComponent::Get()
                              ->GetPlayerManager()
                              ->GetMainPlayer()
                              ->GetPNearestTCVillage();

    static char villagerDef[256];
    static bool disableVillager = true;
    static bool toggleGuardVillagers = true;

    if (!village) {
      ImGui::TextColored(
          {1.f, 0.3f, 0.3f, 1.f},
          GetLang()
              .ReadString("Village", "village_no_village", "No Village")
              .c_str());
      return;
    }

    ImGui::InputText(GetLang()
                         .ReadString("Village", "village_villager_def",
                                     "Villager Definition")
                         .c_str(),
                     villagerDef, sizeof(villagerDef));
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Village", "village_definition_help",
        "Enter an internal villager definition name, not the displayed name. Changes affect village members of that definition.").c_str());

    if (ImGui::Button(
            (const char *)(disableVillager
                               ? GetLang()
                                     .ReadString("Village",
                                                 "village_disable_villager",
                                                 "Disable Villager")
                                     .c_str()
                               : GetLang()
                                     .ReadString("Village",
                                                 "village_enable_villager",
                                                 "Enable Villager")
                                     .c_str()))) {
      CCharString defName(villagerDef);
      village->EnableVillagerDefTypes(villagerDef, &defName);

      disableVillager = !disableVillager;
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang()
                       .ReadString("Village", "village_help",
                                   "Disables creature by definition, works "
                                   "only for village member.")
                       .c_str());
    ImGui::Separator();
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("Village", "village_enable_guards", "Enable Guards")
                .c_str(),
            &toggleGuardVillagers)) {
      village->EnableGuards(toggleGuardVillagers);
    }
    if (ImGui::Button(
            GetLang()
                .ReadString("Village", "village_clear_crimes", "Clear Crimes")
                .c_str(),
            {-FLT_MIN, 0})) {
      village->ClearCrimes();
    }
    if (ImGui::Button(
            GetLang()
                .ReadString("Village", "village_limbo", "Village Limbo")
                .c_str(),
            {-FLT_MIN, 0})) {
      village->SetVillageLimbo(1);
    }
    DrawGuardRespawns(village);
  }
}

void FableMenu::DrawObjectsTab() {
  static CVector position = {};
  static int objectId = 0;
  static char objectName[512] = {};
  CPlayer *player =
      CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();

  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Objects", "obj_spawner_text", "Object Spawner")
              .c_str())) {
    ImGui::TextWrapped(GetLang()
                           .ReadString("Objects", "obj_spawn_position",
                                       "Spawn Position (X | Y | Z)")
                           .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::InputFloat3("", &position.X);
    ImGui::PopItemWidth();
    if (ImGui::Button(GetLang()
                          .ReadString("Objects", "obj_get_player_pos",
                                      "Get Player Position")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      if (player)
        position = *player->GetCharacterThing()->GetPosition();
    }

    ImGui::Text(
        GetLang().ReadString("Objects", "obj_name", "Object Name").c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang()
                       .ReadString("Objects", "obj_help",
                                   "Object list is available in Help menu.")
                       .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::InputText("##object", objectName, sizeof(objectName));
    ImGui::PopItemWidth();

    if (ImGui::Button(
            GetLang().ReadString("Objects", "obj_get_id", "Get ID").c_str(),
            {-FLT_MIN, 0}))
      objectId = GetThingID(objectName);

    ImGui::InputInt(
        GetLang().ReadString("Objects", "obj_id", "Object ID").c_str(),
        &objectId);

    if (objectId <= 0)
      ImGui::TextWrapped(
          GetLang()
              .ReadString("Objects", "obj_invalid_id", "Invalid object ID!")
              .c_str());
    else if (getById(object_dir, objectId).second.crash == "1")
      ImGui::TextColored(
          ImVec4(1.f, 0.3f, 0.3f, 1.f),
          GetLang()
              .ReadString("Objects", "obj_crash_warning",
                          "This object is known to crash the game, spawning "
                          "it is disabled.")
              .c_str());
    else if (ImGui::Button(
                 GetLang()
                     .ReadString("Objects", "obj_create", "Create Object")
                     .c_str())) {
      LogDebug("Creating object %d", objectId);
      CreateThing(objectId, &position, 0, 0, 0, "newObj");
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Objects", "obj_region_buildings", "Region Buildings")
              .c_str())) {
    static std::vector<char> objectDataWindowsOpen;
    std::vector<CThing*> regionBuildings = GetRegionThings(3);
    size_t buildingCount = regionBuildings.size();
    CTCHeroStats *heroStats =
        (CTCHeroStats *)player->GetCharacterThing()->GetTC(TCI_HERO_STATS);
    int shopsCount = 0;
    objectDataWindowsOpen.resize(buildingCount, false);

    for (auto building : regionBuildings) {
      if (building->HasTC(TCI_SHOP))
        shopsCount++;
    }
    ImGui::Text(
        GetLang()
            .ReadString("Objects", "obj_shops_in_region", "Shops In Region: %d")
            .c_str(),
        shopsCount);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Objects", "obj_buildings_bulk_help",
        "These buttons act on the current location: open doors, evict residents or transfer ownership of buyable buildings. They can affect quests and property; save first.").c_str());
    ImGui::Separator();
    if (ImGui::Button(
            GetLang()
                .ReadString("Objects", "obj_unlock_doors", "Unlock All Doors")
                .c_str())) {
      std::vector<CThing *> allObjects = GetRegionThings(5);
      for (auto object : allObjects) {
        CTCDoor *door = (CTCDoor *)object->GetTC(TCI_DOOR);
        if (door) {
          door->Open((CTCAnimationComplex *)1);
        }
      }
    }
    ImGui::SameLine();
    if (ImGui::Button(GetLang()
                          .ReadString("Objects", "obj_evict_residents",
                                      "Evict All Residents")
                          .c_str())) {
      for (auto building : regionBuildings) {
        CTCBuyableHouse *buyable =
            (CTCBuyableHouse *)building->GetTC(TCI_BUYABLE_HOUSE);

        if (buyable) {
          buyable->Evict();
        }
      }
    }
    ImGui::SameLine();
    if (ImGui::Button(
            GetLang()
                .ReadString("Objects", "obj_own_buildings", "Own All Buildings")
                .c_str())) {
      for (auto building : regionBuildings) {
        if (building->HasTC(TCI_BUYABLE_HOUSE)) {
          CTCBuyableHouse *buyable =
              (CTCBuyableHouse *)building->GetTC(TCI_BUYABLE_HOUSE);
          buyable->SetOwnedByPlayer(heroStats);
        }
      }
    }
    if (buildingCount != 0) {
      int i = 0;
      ImGui::BeginChild("##regionBuildingList",
                        {0, -ImGui::GetFrameHeightWithSpacing() + 400}, true);
      for (CThing *object : regionBuildings) {
        CDefString *defName = object->GetDefName();
        CCharString buffer;
        CDefString::GetString(&buffer, defName->tablePos);
        char *charDefName = buffer.GetStringData();
        const char *thingName = (const char *)charDefName;

        std::string displayName = thingName;
        auto result = findValue(building_dir, thingName);
        if (!isPairEmpty(result)) {
          displayName = result.second.translate;
        }

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.15f, 0.75f, 0.35f, 1.0f));
        ImGui::LabelText("", displayName.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine();
        char *isOpen = &objectDataWindowsOpen[i];
        ImGui::PushID(i);
        if (ImGui::Button(
                GetLang()
                    .ReadString("Objects", "obj_open_data", "Open Data")
                    .c_str())) {
          *isOpen = !(*isOpen);
        }
        ImGui::PopID();

        char windowTitle[256];
        snprintf(windowTitle, sizeof(windowTitle), "%s##%d",
                 displayName.c_str(), i);

        if (*isOpen) {
          FableMenu::DrawObjectData(windowTitle, object, (bool *)isOpen);
        }
        i++;
      }
      ImGui::EndChild();
    }
  }

  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Objects", "obj_region_objects", "Region Objects")
              .c_str())) {
    static std::vector<char> objectDataWindowsOpen;
    std::vector<CThing *> allObjects = GetRegionThings(5);
    size_t objectCount = allObjects.size();
    objectDataWindowsOpen.resize(objectCount, false);
    static ImGuiTextFilter filter;
    static bool canTakeStockItems;
    if (ImGui::Checkbox(GetLang()
                            .ReadString("Objects", "obj_can_take_shop",
                                         "Can Take Shop Items")
                            .c_str(),
                        &canTakeStockItems)) {
      std::vector<CThing *> stockItems;
      for (CThing *object : allObjects) {
        if (object->HasTC(TCI_STOCK_ITEM))
          stockItems.push_back(object);
      }
      if (canTakeStockItems) {
        for (CThing *stockItem : stockItems) {
          CCharString AddToInventory((char *)"CTCActionUsePutInInventory");
          stockItem->AddTC(&AddToInventory, 0, 0);
        }
        Patch<char>(0x773538, 0x75);
      } else {
        for (CThing *stockItem : stockItems) {
          if (stockItem->HasTC(TCI_ON_ACTION_USE))
            stockItem->RemoveTC(TCI_ON_ACTION_USE);
        }
        Patch<char>(0x773538, 0x74);
      }
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Objects", "obj_stock_help",
        "Changes how stock items in the current location can be picked up. Switching it off also removes their action-use component; use caution with shops.").c_str());
    ImGui::Separator();
    ImGui::Text(
        GetLang().ReadString("Objects", "obj_list_search", "Search").c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    filter.Draw("##rolist");
    ImGui::PopItemWidth();
    ImGui::BeginChild("##regionObjectsList",
                      {0, -ImGui::GetFrameHeightWithSpacing() + 400}, true);
    if (objectCount != 0) {
      int i = 0;
      for (CThing *object : allObjects) {
        CDefString *defName = object->GetDefName();
        CCharString buffer;
        CDefString::GetString(&buffer, defName->tablePos);
        char *charDefName = buffer.GetStringData();
        const char *thingName = (const char *)charDefName;

        std::string displayName = thingName;
        auto result = findValue(object_dir, thingName);
        if (!isPairEmpty(result)) {
          displayName = result.second.translate;
        }

        if (PassFilterNoCase(
                filter, (displayName + " " + thingName).c_str())) {
          ImGui::PushStyleColor(ImGuiCol_Text,
                                ImVec4(0.15f, 0.75f, 0.35f, 1.0f));
          ImGui::LabelText("", displayName.c_str());
          ImGui::PopStyleColor();
          ImGui::SameLine();
          char *isOpen = &objectDataWindowsOpen[i];
          ImGui::PushID(i);
          if (ImGui::Button(
                  GetLang()
                      .ReadString("Objects", "obj_open_data", "Open Data")
                      .c_str())) {
            *isOpen = !(*isOpen);
          }
          ImGui::PopID();

          char windowTitle[256];
          snprintf(windowTitle, sizeof(windowTitle), "%s##%d",
                   displayName.c_str(), i);

          if (*isOpen) {
            FableMenu::DrawObjectData(windowTitle, object, (bool *)isOpen);
          }
          ++i;
        }
      }
    }
    ImGui::EndChild();
  }
}

void FableMenu::DrawAppearanceCollapse(CThing *thing) {
  static int alpha = 255;
  ImGui::SliderInt(
      GetLang().ReadString("Appearance", "ap_alpha", "Alpha").c_str(), &alpha,
      0, 255);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_alpha_help",
      "Controls visibility: 0 is transparent and 255 is opaque. Press Update to apply appearance changes.").c_str());

  static ImVec4 appearanceColor = {1.0, 1.0, 1.0, 1.0};
  ImGui::ColorEdit3(
      GetLang().ReadString("Appearance", "ap_color", "Color").c_str(),
      (float *)&appearanceColor);

  static bool highlight = false;
  static ImVec4 highlightColor = {1.0, 1.0, 1.0, 1.0};

  ImGui::Checkbox(
      GetLang()
          .ReadString("Appearance", "ap_change_highlight", "Change Highlight")
          .c_str(),
      &highlight);

  if (highlight) {
    ImGui::ColorEdit4(
        GetLang().ReadString("Appearance", "ap_highlight", "Highlight").c_str(),
        (float *)&highlightColor);
  }

  CRGBAFloat acolor(appearanceColor.x, appearanceColor.y, appearanceColor.z,
                    appearanceColor.w);
  CRGBAFloat hcolor(highlightColor.x, highlightColor.y, highlightColor.z,
                    highlightColor.w);

  static float scale = 1.0f;

  CTCGraphicAppearance *ga =
      (CTCGraphicAppearance *)thing->GetTC(TCI_GRAPHIC_APPEARANCE_NEW);

  ImGui::InputFloat(
      GetLang().ReadString("Appearance", "ap_scale", "Scale").c_str(), &scale);

  if (ImGui::Button(
          GetLang()
              .ReadString("Appearance", "ap_btn_update", "Update##Appearance")
              .c_str(),
          {-FLT_MIN, 0})) {
    if (ga) {
      ga->SetAlpha(alpha);
      ga->SetColor(&acolor.GetUINTColor(), ga);

      if (highlight)
        ga->SetAsHighlighted(5, 0, &hcolor.GetUINTColor(), 1, 1,
                             MESH_EFFECT_PRIORITY_SHIELD_SPELL_SPECIAL_OVERRIDE,
                             ga);

      ga->SetScale(scale);
    }
  }

  if (ImGui::Button(GetLang()
                        .ReadString("Appearance", "ap_btn_clear_highlight",
                                    "Clear Highlight")
                        .c_str(),
                    {-FLT_MIN, 0})) {
    ga->ClearHighlighted(ga);
  }

  CTCLight *light = (CTCLight *)thing->GetTC(TCI_LIGHT);

  if (light) {
    ImGui::Separator();
    ImGui::Text(
        GetLang().ReadString("Appearance", "ap_light", "Light").c_str());
    ImGui::Separator();
    static float lightFlicker = 1.0f;
    static float innerRadius = 1.0f;
    static float outerRadius = 10.0f;
    static ImVec4 lightColor = {1.0, 1.0, 1.0, 1.0};

    if (ImGui::InputFloat(
            GetLang()
                .ReadString("Appearance", "ap_inner_radius", "Inner Radius")
                .c_str(),
            &innerRadius)) {
      light->SetInnerRadius(innerRadius);
    }
    if (ImGui::InputFloat(
            GetLang()
                .ReadString("Appearance", "ap_outer_radius", "Outer Radius")
                .c_str(),
            &outerRadius)) {
      light->SetOuterRadius(outerRadius);
    }
    if (ImGui::ColorEdit3(
            GetLang()
                .ReadString("Appearance", "ap_light_color", "Light Color")
                .c_str(),
            (float *)&lightColor)) {
      CRGBAFloat lcolor = {lightColor.x, lightColor.y, lightColor.z,
                           lightColor.w};
      light->SetColour(&lcolor.GetUINTColor());
    }
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("Appearance", "ap_enable_light", "Enable Light")
                .c_str(),
            &light->m_bActive)) {
      light->SetOverridden(1);
      light->SetActive(light->m_bActive);
    }
  }
}

void DrawAnimationCollapse(CThing *thing) {
  static char animInputName[256] = {};
  static bool useInput;
  static int selectedAnimation;
  static bool stayOnLastFrame;
  static bool useMovement;
  static bool addAsQueuedAction;
  static bool waitForAnimToFinish;
  static bool usePhysics;
  static bool allowLooking;
  static bool looping;
  static int numLoops;
  static int animPriority;

  ImGui::Separator();
  ImGui::Text(
      GetLang().ReadString("Animation", "anim_text", "Animations").c_str());
  ImGui::Separator();
  if (!useInput) {
    if (ImGui::BeginCombo("##animations",
                          getById(creature_animations_dir, selectedAnimation)
                              .second.translate.c_str())) {
      const std::string selectID = "";
      for (auto &pair : creature_animations_dir) {
        int intKey = std::stoi(pair.first);
        bool isSelected = (selectedAnimation == intKey);

        if (ImGui::Selectable(pair.second.translate.c_str(), isSelected)) {
          selectedAnimation = intKey;
        }

        if (isSelected) {
          ImGui::SetItemDefaultFocus();
        }
      }
      ImGui::EndCombo();
    }
  } else {
    ImGui::InputText("##anim", animInputName, sizeof(animInputName));
  }
  ImGui::SameLine();
  ImGui::Text(
      GetLang().ReadString("Animation", "anim_name", "Animation Name").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Animation", "anim_options_help",
      "Select an animation or enter its internal name. Looping repeats it; movement and physics options control how it plays. Priority affects action ordering. An unsuitable animation may interrupt behavior.").c_str());
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_manual_input", "Manual Input##anim")
          .c_str(),
      &useInput);
  ImGui::SameLine();
  ImGui::Checkbox(
      GetLang().ReadString("Animation", "anim_looping", "Looping").c_str(),
      &looping);
  ImGui::SameLine();
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_use_physics", "Use Physics")
          .c_str(),
      &usePhysics);
  ImGui::SameLine();
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_use_movement", "Use Movement")
          .c_str(),
      &useMovement);
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_allow_looking", "Allow Looking")
          .c_str(),
      &allowLooking);
  ImGui::SameLine();
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_stay_last_frame", "Stay In Last Frame")
          .c_str(),
      &stayOnLastFrame);
  ImGui::SameLine();
  ImGui::Checkbox(GetLang()
                      .ReadString("Animation", "anim_wait_finish",
                                  "Wait For Anim To Finish")
                      .c_str(),
                  &waitForAnimToFinish);
  ImGui::Separator();
  ImGui::InputInt(
      GetLang()
          .ReadString("Animation", "anim_priority", "Animation Priority")
          .c_str(),
      &animPriority);
  if (looping)
    ImGui::InputInt(
        GetLang()
            .ReadString("Animation", "anim_num_loops", "Number Loops")
            .c_str(),
        &numLoops);
  if (ImGui::Button(
          GetLang()
              .ReadString("Animation", "anim_btn_play", "Play Animation")
              .c_str(),
          {-FLT_MIN, 0})) {
    CTCScriptedControl *scriptControl =
        (CTCScriptedControl *)thing->GetTC(TCI_SCRIPTED_CONTROL);
    CTCScriptedControl::CActionBase *animation =
        (CTCScriptedControl::CActionBase *)GameMalloc(180);

    std::string animationName;
    if (!useInput) {
      animationName =
          getById(creature_animations_dir, selectedAnimation).second.original;
    } else {
      animationName = animInputName;
    }

    Notifications->SetNotificationTime(2500);
    Notifications->PushNotification(animationName.c_str());
    CCharString name((char *)animationName.c_str());

    new (animation) CActionPlayAnimation(
        animation, &name, stayOnLastFrame, looping, numLoops, useMovement,
        animPriority, 0, waitForAnimToFinish, usePhysics, false, allowLooking);
    scriptControl->AddAction(animation);
  }
}

void FableMenu::DrawActionsCollapse(CThing *thing) {
  DrawAnimationCollapse(thing);

  ImGui::Separator();
  ImGui::Text(
      GetLang().ReadString("Actions", "act_carrying", "Carrying").c_str());
  ImGui::Separator();

  static bool destroyDropped = false;
  ImGui::Checkbox(GetLang()
                      .ReadString("Actions", "act_destroy_dropped",
                                  "Destroy Dropped Weapon")
                      .c_str(),
                  &destroyDropped);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Actions", "act_destroy_help",
      "When dropping a weapon, also removes the equipped item from inventory. This can permanently remove the item.").c_str());
  if (ImGui::Button(GetLang()
                        .ReadString("Actions", "act_take_crate", "Take Crate")
                        .c_str())) {
    FableMenu::TakeActionItem(thing,
                              (char *)"OBJECT_CRATE_SMALL_EXPLOSIVE_01_USABLE");
  }
  ImGui::SameLine();
  if (ImGui::Button(
          GetLang()
              .ReadString("Actions", "act_drop_carried", "Drop Carried")
              .c_str())) {
    // Patch to make it work for swords
    Patch<char>(0x845D86 + 1, 0x84);

    CCreatureAction_DropWeapon *drop =
        (CCreatureAction_DropWeapon *)GameMalloc(100);
    new (drop) CCreatureAction_DropWeapon(drop, thing);

    thing->SetCurrentAction((CTCBase *)drop);

    CTCCarrying *carrying = (CTCCarrying *)thing->GetTC(TCI_CARRYING);

    if (carrying) {
      CThing *primarySlotThing = carrying->GetThingInPrimarySlot();

      if (destroyDropped && primarySlotThing) {
        if (primarySlotThing->HasTC(TCI_INVENTORY_ITEM)) {
          CTCInventoryItem *item =
              (CTCInventoryItem *)primarySlotThing->GetTC(TCI_INVENTORY_ITEM);
          item->RemoveFromInventory();
        }
      }
    }
  }
  ImGui::Separator();
  if (ImGui::Button(GetLang()
                        .ReadString("Actions", "act_finish_action",
                                    "Finish Current Action")
                        .c_str())) {
    thing->FinishCurrentAction();
  }
}

void FableMenu::DrawPhysicsCollapse(CThing *thing) {
  ImGui::Separator();
  ImGui::Text(GetLang().ReadString("Physics", "phys_xyz", "X | Y | Z").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Physics", "phys_coordinates_help",
      "Position and velocity use world coordinates; Forward and Up set orientation vectors. Incorrect values can move or rotate an entity unexpectedly.").c_str());
  ImGui::Separator();
  CTCPhysicsStandard *physics = (CTCPhysicsStandard *)thing->GetTC(TCI_PHYSICS);
  ImGui::InputFloat3(
      GetLang().ReadString("Physics", "phys_position", "Position").c_str(),
      &physics->GetPosition()->X);
  if (thing->HasTC(TCI_HERO_STATS))
    ImGui::InputFloat3(
        GetLang().ReadString("Physics", "phys_velocity", "Velocity").c_str(),
        &physics->GetVelocity()->X);
  ImGui::Separator();
  ImGui::InputFloat3(
      GetLang().ReadString("Physics", "phys_forward", "Forward").c_str(),
      &physics->GetRHSet()->Forward.X);
  ImGui::InputFloat3(GetLang().ReadString("Physics", "phys_up", "Up").c_str(),
                     &physics->GetRHSet()->Up.X);
  ImGui::Separator();

  bool isPhysicsEnabled = physics->IsPhysicsEnabled();

  if (ImGui::Checkbox(
          GetLang()
              .ReadString("Physics", "phys_enable_phys", "Enable Physics")
              .c_str(),
          &isPhysicsEnabled)) {
    physics->EnablePhysics(isPhysicsEnabled);
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Physics", "phys_enable_help",
      "Controls this entity's physics simulation. Disabling it can stop normal movement or interactions.").c_str());
}

void FableMenu::DrawObjectData(const char *windowTitle, CThing *object,
                               bool *isOpen) {
  if (!object) {
    *isOpen = false;
  }
  if (*isOpen) {
    ImGui::SetNextWindowPos({700, 200}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({600, 400}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(windowTitle, isOpen)) {
      CTCBuyableHouse *buyableHouse =
          (CTCBuyableHouse *)object->GetTC(TCI_BUYABLE_HOUSE);

      ImGui::Separator();
      ImGui::Text(
          GetLang().ReadString("ObjData", "od_object", "Object").c_str());
      ImGui::Separator();

      if (ImGui::Button(
              GetLang().ReadString("ObjData", "od_show", "Show").c_str())) {
        object->SetInLimbo(0);
      }
      ImGui::SameLine();
      if (ImGui::Button(
              GetLang().ReadString("ObjData", "od_hide", "Hide").c_str())) {
        object->SetInLimbo(1);
      }
      if (object->HasTC(TCI_STOCK_ITEM) ||
          object->HasTC(TCI_HERO_RECEIVE_ITEMS)) {
        if (ImGui::Button(GetLang()
                              .ReadString("ObjData", "od_add_inventory",
                                          "Add To Inventory")
                              .c_str())) {
          CThing *playerCharacter = CMainGameComponent::Get()
                                        ->GetPlayerManager()
                                        ->GetMainPlayer()
                                        ->GetCharacterThing();
          CCreatureAction_AddRealObjectToInventory *addToInventory =
              (CCreatureAction_AddRealObjectToInventory *)GameMalloc(180);
          new (addToInventory) CCreatureAction_AddRealObjectToInventory(
              addToInventory, playerCharacter, object);
          playerCharacter->SetCurrentAction((CTCBase *)addToInventory);
        }
      }
      if (!buyableHouse) {
        if (ImGui::Button(GetLang()
                              .ReadString("ObjData", "od_teleport_to_player",
                                          "Teleport To Player Position")
                              .c_str())) {
          CTCPhysicsStandard *objectPhysics =
              (CTCPhysicsStandard *)object->GetTC(TCI_PHYSICS);
          CThing *playerCharacter = CMainGameComponent::Get()
                                        ->GetPlayerManager()
                                        ->GetMainPlayer()
                                        ->GetCharacterThing();
          objectPhysics->SetPosition(playerCharacter->GetPosition());
          objectPhysics->EnablePhysics(0);
        }
      }
      ImGui::SameLine();
      if (ImGui::Button(GetLang()
                            .ReadString("ObjData", "od_teleport_player_to",
                                        "Teleport Player to position")
                            .c_str())) {

        CPlayer *plr =
            CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
        if (plr) {
          CThing *t = plr->GetCharacterThing();
          *t->GetPosition() = *object->GetPosition();
        }
      }
      CTCChest *chest = (CTCChest *)object->GetTC(TCI_CONTAINER);
      if (chest) {
        ImGui::Separator();
        ImGui::Text(
            GetLang().ReadString("ObjData", "od_chest", "Chest").c_str());
        ImGui::Separator();

        if (ImGui::Button(
                GetLang().ReadString("ObjData", "od_open", "Open").c_str(),
                {-FLT_MIN, 0})) {
          chest->Open();
        }
        if (ImGui::Button(
                GetLang().ReadString("ObjData", "od_close", "Close").c_str(),
                {-FLT_MIN, 0})) {
          chest->Close();
        }
      }
      if (buyableHouse) {
        ImGui::Separator();
        ImGui::Text(
            GetLang()
                .ReadString("ObjData", "od_house_features", "House Features")
                .c_str());
        ImGui::Separator();
        bool isUsed = buyableHouse->isBuildingBeingUsed(0);
        ImGui::Text(
            GetLang()
                .ReadString("ObjData", "od_is_occupied", "Is Occupied: %s")
                .c_str(),
            isUsed ? GetLang().ReadString("ObjData", "od_is_yes", "Yes").c_str()
                   : GetLang().ReadString("ObjData", "od_is_no", "No").c_str());

        if (ImGui::Button(
                GetLang()
                    .ReadString("ObjData", "od_remove_owner", "Remove Owner")
                    .c_str())) {
          buyableHouse->Evict();
        }
        ImGui::SameLine();
        if (ImGui::Button(
                GetLang()
                    .ReadString("ObjData", "od_set_rented", "Set Rented")
                    .c_str())) {
          buyableHouse->SetRented(1);
        }
        ImGui::SameLine();
        if (ImGui::Button(GetLang()
                              .ReadString("ObjData", "od_set_owned",
                                          "Set Owned By Player")
                              .c_str())) {
          CThing *playerCharacter = CMainGameComponent::Get()
                                        ->GetPlayerManager()
                                        ->GetMainPlayer()
                                        ->GetCharacterThing();
          CTCHeroStats *heroStats =
              (CTCHeroStats *)playerCharacter->GetTC(TCI_HERO_STATS);
          if (heroStats)
            buyableHouse->SetOwnedByPlayer(heroStats);
        }
      }
      ImGui::Separator();
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("ObjData", "od_physics", "Physics")
                  .c_str())) {
        DrawPhysicsCollapse(object);
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("ObjData", "od_appearance", "Appearance")
                  .c_str())) {
        static std::unordered_map<CThing *, int> customModels;
        DrawCustomModel(object, customModels[object], true);
        DrawAppearanceCollapse(object);
      }
      ImGui::End();
    }
  }
}

void FableMenu::DrawCreatureData(const char *windowTitle,
                                 CreatureDataWindow &window) {
  CThing *creature = window.creature;
  bool *isOpen = &window.isOpen;
  if (!creature)
    return;
  if (!creature) {
    *isOpen = false;
  }
  if (*isOpen) {
    ImGui::SetNextWindowPos({700, 200}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({600, 500}, ImGuiCond_FirstUseEver);

    if (ImGui::Begin(windowTitle, isOpen)) {
      ImGui::Separator();
      ImGui::Text(GetLang().ReadString("CrtData", "cd_data", "Data").c_str());
      ImGui::Separator();

      if (ImGui::InputFloat(
              GetLang().ReadString("CrtData", "cd_health", "Health").c_str(),
              &creature->m_fHealth)) {
        if (creature->m_fHealth > creature->m_fMaxHealth)
          creature->m_fMaxHealth = creature->m_fHealth;
      }
      if (ImGui::Button(
              GetLang().ReadString("CrtData", "cd_kill", "Kill").c_str())) {
        creature->Kill(true);
        *isOpen = false;
      }
      ImGui::SameLine();
      if (ImGui::Button(GetLang()
                            .ReadString("CrtData", "cd_teleport_to_player",
                                        "Teleport To Player Position")
                            .c_str())) {
        CTCPhysicsStandard *creaturePhysics =
            (CTCPhysicsStandard *)creature->GetTC(TCI_PHYSICS);
        CThing *playerCharacter = CMainGameComponent::Get()
                                      ->GetPlayerManager()
                                      ->GetMainPlayer()
                                      ->GetCharacterThing();
        if (creaturePhysics && playerCharacter)
          creaturePhysics->SetPosition(playerCharacter->GetPosition());
      }
      ImGui::SameLine();
      if (ImGui::Button(GetLang()
                            .ReadString("CrtData", "cd_teleport_player_to",
                                        "Teleport Player to position")
                            .c_str())) {

        CPlayer *plr =
            CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
        if (plr) {
          CThing *t = plr->GetCharacterThing();
          *t->GetPosition() = *creature->GetPosition();
        }
      }
      if (ImGui::Button(
              GetLang()
                  .ReadString("CrtData", "cd_limbo", "Finish Current Action")
                  .c_str())) {
        creature->FinishCurrentAction();
        creature->ClearQueuedActions();
      }
      ImGui::Separator();
      ImGui::Text(GetLang()
                      .ReadString("Actions", "act_finish_action", "Limbo")
                      .c_str());
      ImGui::Separator();
      if (ImGui::Button(
              GetLang().ReadString("CrtData", "cd_show", "Show").c_str())) {
        creature->SetInLimbo(0);
      }
      ImGui::SameLine();
      if (ImGui::Button(
              GetLang().ReadString("CrtData", "cd_hide", "Hide").c_str())) {
        creature->SetInLimbo(1);
      }
      ImGui::SameLine();
      ShowHelpMarker(GetLang().ReadString("CrtData", "cd_limbo_help",
          "Show and Hide change the creature's limbo state; they do not finish its current action. Finish Current Action also clears its queued actions. Either can disrupt scripted behavior.").c_str());
      ImGui::Separator();
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("CrtData", "cd_behavior", "Behavior")
                  .c_str())) {
        CGameScriptInterface *script =
            CMainGameComponent::Get()->GetWorld()->GetScriptInterface();
        if (script) {
          bool canBeKilled = creature->CanBeKilled();
          if (ImGui::Checkbox(
                  GetLang().ReadString("CrtData", "cd_can_be_killed", "Can Be Killed").c_str(),
                  &canBeKilled)) {
            script->EntitySetAsKillable(creature, canBeKilled);
          }
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("CrtData", "cd_killable_help",
              "Changes the creature's killable flags. Other game rules may still prevent its death; killing important characters may disrupt quests.").c_str());
        }
        ImGui::Separator();
        ImGui::Text(
            GetLang().ReadString("CrtData", "cd_brain", "Brain").c_str());
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("CrtData", "cd_brain_help",
            "Changes the creature's behavior definition. An unsuitable definition can disrupt its reactions or scripts; save before experimenting.").c_str());
        ImGui::Separator();
        int &brainID = window.brainID;

        std::string currentDisplay = szBrainNames[brainID];
        auto result = findValue(brain_dir, szBrainNames[brainID]);
        if (!isPairEmpty(result)) {
          currentDisplay = result.second.translate;
        }

        if (ImGui::BeginCombo("##CreatureBrain", currentDisplay.c_str())) {
          for (int i = 0; i < IM_ARRAYSIZE(szBrainNames); i++) {
            std::string displayText = szBrainNames[i];
            auto result2 = findValue(brain_dir, szBrainNames[i]);
            if (!isPairEmpty(result2)) {
              displayText = result2.second.translate;
            }

            bool isSelected = (brainID == i);

            if (ImGui::Selectable(displayText.c_str(), isSelected)) {
              brainID = i;
            }

            if (isSelected) {
              ImGui::SetItemDefaultFocus();
            }
          }
          ImGui::EndCombo();
        }

        ImGui::SameLine();
        ImGui::Text(GetLang()
                        .ReadString("CrtData", "cd_brain_name", "Brain Name")
                        .c_str());

        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_set_brain", "Set Brain")
                    .c_str(),
                {-FLT_MIN, 0})) {
          ImGui::Text(
              GetLang().ReadString("CrtData", "cd_brain", "Brain").c_str());
          ImGui::Separator();
          CCharString brainName((char *)szBrainNames[brainID]);
          CGameDefinitionManager *defManager =
              CGameDefinitionManager::GetDefinitionManager();

          int brainIndex = defManager->GetDefGlobalIndexFromName(&brainName);

          int brawlik[1];
          brawlik[0] = 0;

          defManager->GetOpinionPersonalitDef(brainIndex, brawlik);

          creature->SetNewBrain(brawlik[0]);
        }

        ImGui::Separator();
        ImGui::Text(
            GetLang().ReadString("CrtData", "cd_combat", "Combat").c_str());
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("CrtData", "cd_combat_help",
            "Selects the creature's combat definition. An incompatible choice can produce unexpected combat behavior.").c_str());
        ImGui::Separator();

        int &attackStyleID = window.attackStyleID;

        std::string currentDisplayA = szAttackStyleNames[attackStyleID];
        auto resultA = findValue(attack_dir, szAttackStyleNames[attackStyleID]);
        if (!isPairEmpty(result)) {
          currentDisplayA = resultA.second.translate;
        }

        if (ImGui::BeginCombo("##CreatureAttackStyle",
                              currentDisplayA.c_str())) {
          for (int i = 0; i < IM_ARRAYSIZE(szAttackStyleNames); i++) {
            std::string displayText = szAttackStyleNames[i];
            auto result2 = findValue(attack_dir, szAttackStyleNames[i]);
            if (!isPairEmpty(result2)) {
              displayText = result2.second.translate;
            }

            bool isSelected = (attackStyleID == i);

            if (ImGui::Selectable(displayText.c_str(), isSelected)) {
              attackStyleID = i;
            }

            if (isSelected) {
              ImGui::SetItemDefaultFocus();
            }
          }
          ImGui::EndCombo();
        }

        ImGui::SameLine();
        ImGui::Text(GetLang()
                        .ReadString("CrtData", "cd_combat_name", "Combat Name")
                        .c_str());

        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_set_combat", "Set Combat")
                    .c_str(),
                {-FLT_MIN, 0})) {
          CGameDefinitionManager *defManager =
              CGameDefinitionManager::GetDefinitionManager();
          CCharString combatName((char *)szAttackStyleNames[attackStyleID]);

          int combatType = 0;
          defManager->GetBrainDef(&combatName, &combatType);

          CTCCombat *combat = (CTCCombat *)creature->GetTC(TCI_COMBAT);
          combat->SetCombatType(&combatType);
        }

        if (creature->HasTC(TCI_ENEMY)) {
          ImGui::Separator();
          ImGui::Text(
              GetLang().ReadString("CrtData", "cd_faction", "Faction").c_str());
          ImGui::SameLine();
          ShowHelpMarker(GetLang().ReadString("CrtData", "cd_faction_help",
              "Changes the creature's faction, which can affect its relationships and hostility. Quest scripts may depend on the original faction.").c_str());
          ImGui::Separator();
          CThing *playerCharacter = CMainGameComponent::Get()
                                        ->GetPlayerManager()
                                        ->GetMainPlayer()
                                        ->GetCharacterThing();
          CTCEnemy *enemy = (CTCEnemy *)creature->GetTC(TCI_ENEMY);

          bool isEnemy = enemy->IsEnemyOf(playerCharacter);
          ImGui::Text(
              GetLang()
                  .ReadString("CrtData", "cd_is_enemy", "Is Hero Enemy: %s")
                  .c_str(),
              isEnemy
                  ? GetLang().ReadString("CrtData", "cd_is_yes", "Yes").c_str()
                  : GetLang().ReadString("CrtData", "cd_is_no", "No").c_str());

          int &factionID = window.factionID;

          std::string currentDisplay = szFactions[factionID];
          auto result = findValue(factions_dir, szFactions[factionID]);
          if (!isPairEmpty(result)) {
            currentDisplay = result.second.translate;
          }

          if (ImGui::BeginCombo("##CreatureFaction", currentDisplay.c_str())) {
            for (int i = 0; i < IM_ARRAYSIZE(szFactions); i++) {
              std::string displayText = szFactions[i];
              auto result2 = findValue(factions_dir, szFactions[i]);
              if (!isPairEmpty(result2)) {
                displayText = result2.second.translate;
              }

              bool isSelected = (factionID == i);

              if (ImGui::Selectable(displayText.c_str(), isSelected)) {
                factionID = i;
              }

              if (isSelected) {
                ImGui::SetItemDefaultFocus();
              }
            }
            ImGui::EndCombo();
          }
          ImGui::SameLine();
          ImGui::Text(
              GetLang()
                  .ReadString("CrtData", "cd_faction_name", "Faction Name")
                  .c_str());
          if (ImGui::Button(
                  GetLang()
                      .ReadString("CrtData", "cd_set_faction", "Set Faction")
                      .c_str(),
                  {-FLT_MIN, 0})) {
            CCharString factionName((char *)szFactions[factionID]);
            enemy->SetFaction(&factionName);
          }
        }
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Physics", "phys_text", "Physics")
                  .c_str())) {
        DrawPhysicsCollapse(creature);
      }
      if (ImGui::CollapsingHeader(
              GetLang().ReadString("CrtData", "cd_modes", "Modes").c_str())) {
        static int creatureModeID = 0;
        CTCCreatureModeManager *modeManager =
            (CTCCreatureModeManager *)creature->GetTC(TCI_ENTITY_MODE_MANAGER);

        std::string currentDisplay = "Unknown";
        auto result =
            findValue(creature_modes_dir, std::to_string(creatureModeID));
        if (!isPairEmpty(result)) {
          currentDisplay = result.second.translate;
        }

        if (ImGui::BeginCombo(
                GetLang()
                    .ReadString("CrtData", "cd_mode_name", "Mode Name")
                    .c_str(),
                currentDisplay.c_str())) {
          for (int n = 0; n < IM_ARRAYSIZE(szCreatureModeNames); n++) {
            std::string displayText = szCreatureModeNames[n];
            auto result2 = findValue(creature_modes_dir, std::to_string(n));
            if (!isPairEmpty(result2)) {
              displayText = result2.second.translate;
            }

            bool is_selected = (creatureModeID == n);
            if (ImGui::Selectable(displayText.c_str(), is_selected))
              creatureModeID = n;
            if (is_selected)
              ImGui::SetItemDefaultFocus();
          }
          ImGui::EndCombo();
        }
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("CrtData", "cd_modes_help",
            "Adds or removes the selected creature mode. Reset removes active modes and restores the default; changing modes may disrupt behavior.").c_str());

        NCreatureMode::EMode creatureMode =
            (NCreatureMode::EMode)creatureModeID;

        if (ImGui::Button(GetLang()
                              .ReadString("CrtData", "cd_add_mode", "Add Mode")
                              .c_str())) {
          modeManager->AddMode(creatureMode);
        }
        ImGui::SameLine();
        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_remove_mode", "Remove Mode")
                    .c_str())) {
          modeManager->RemoveMode(creatureMode);
        }
        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_reset_modes", "Reset Modes")
                    .c_str(),
                {-FLT_MIN, 0})) {
          for (int n = 0; n < IM_ARRAYSIZE(szCreatureModeNames); n++) {
            if (modeManager->IsModeActive((NCreatureMode::EMode)n))
              modeManager->RemoveMode((NCreatureMode::EMode)n);
          }
          modeManager->SetupDefaultMode();
        }
      }

      bool hasAnimationTC = creature->HasTC(TCI_ANIMATION);

      if (!hasAnimationTC) {
        ImGui::BeginDisabled();
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("CrtData", "cd_animations", "Animations")
                  .c_str())) {
        DrawAnimationCollapse(creature);
      }
      if (!hasAnimationTC) {
        ImGui::EndDisabled();
      }

      bool hasCarryngTC = creature->HasTC(TCI_CARRYING);

      if (!hasCarryngTC) {
        ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_hands_unavailable", "Hand slot data unavailable.").c_str());
        ImGui::BeginDisabled();
      }

      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("CrtData", "cd_carrying", "Carrying")
                  .c_str())) {
        int &selectedCarrySlot = window.selectedCarrySlot;
        int &selectedWeaponID = window.selectedWeaponID;
        CTCCarrying *carry = (CTCCarrying *)creature->GetTC(TCI_CARRYING);
        if (!carry) {
          ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_hands_unavailable", "Hand slot data unavailable.").c_str());
        } else {
        bool isCarryWeapon = carry->IsCarryingWeapon(creature);

        ImGui::Text(
            GetLang()
                .ReadString("CrtData", "cd_is_carrying",
                            "Is Carrying Weapons: %s")
                .c_str(),
            isCarryWeapon
                ? GetLang().ReadString("CrtData", "cd_is_yes", "Yes").c_str()
                : GetLang().ReadString("CrtData", "cd_is_no", "No").c_str());

        static const char *szCarrySlots[] = {"CARRY_SLOT_RIGHT_HAND",
                                             "CARRY_SLOT_LEFT_HAND"};
        CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
        static int handSlots[2] = {-1, -1};
        if (defs && (handSlots[0] < 0 || handSlots[1] < 0)) {
          for (int hand = 0; hand < 2; ++hand) {
            CCharString slotName((char *)szCarrySlots[hand]);
            handSlots[hand] = defs->GetDefGlobalIndexFromName(&slotName);
          }
        }
        for (int hand = 0; hand < 2; ++hand) {
          const std::string label = hand == 0
              ? GetLang().ReadString("CrtData", "cd_right_hand", "Right Hand")
              : GetLang().ReadString("CrtData", "cd_left_hand", "Left Hand");
          std::string itemName = GetLang().ReadString("CrtData", "cd_slot_unavailable", "Unavailable");
          if (defs) {
            int slot = handSlots[hand];
            if (slot >= 0) {
              CThing *item = carry->GetThingInCarrySlot(slot);
              if (!item) {
                itemName = GetLang().ReadString("CrtData", "cd_slot_empty", "Empty");
              } else {
                CDefString name;
                CallMethod<0x4C7CC0, CThing *, CDefString *>(item, &name);
                CCharString buffer;
                CDefString::GetString(&buffer, name.tablePos);
                const char *internal = buffer.unk ? buffer.GetStringData() : nullptr;
                if (internal && *internal) {
                  auto translated = findValue(weapons_dir, internal);
                  if (isPairEmpty(translated)) translated = findValue(object_dir, internal);
                  itemName = isPairEmpty(translated) ? internal : translated.second.translate;
                }
              }
            }
          }
          ImGui::Text("%s: %s", label.c_str(), itemName.c_str());
        }

        ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_add_weapon_choice", "Item to add").c_str());

        std::string currentDisplay = szCreatureWeapons[selectedWeaponID];
        auto result = getById(weapons_dir, selectedWeaponID);
        if (!isPairEmpty(result)) {
          currentDisplay = result.second.translate;
        }

        if (ImGui::BeginCombo("##WeaponType", currentDisplay.c_str())) {
          for (int i = 0; i < IM_ARRAYSIZE(szCreatureWeapons); i++) {
            std::string displayText = szCreatureWeapons[i];
            auto result2 = getById(weapons_dir, i);
            if (!isPairEmpty(result2)) {
              displayText = result2.second.translate;
            }

            bool isSelected = (selectedWeaponID == i);

            if (ImGui::Selectable(displayText.c_str(), isSelected)) {
              selectedWeaponID = i;
            }

            if (isSelected) {
              ImGui::SetItemDefaultFocus();
            }
          }
          ImGui::EndCombo();
        }
        ImGui::RadioButton(
            GetLang()
                .ReadString("CrtData", "cd_right_hand", "Right Hand")
                .c_str(),
            &selectedCarrySlot, 0);
        ImGui::SameLine();
        ImGui::RadioButton(
            GetLang()
                .ReadString("CrtData", "cd_left_hand", "Left Hand")
                .c_str(),
            &selectedCarrySlot, 1);
        ImGui::SameLine();
        ImGui::RadioButton(
            GetLang()
                .ReadString("CrtData", "cd_both_hands", "Both Hands")
                .c_str(),
            &selectedCarrySlot, 2);

        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_add_thing", "Add Thing")
                    .c_str())) {
          CGameDefinitionManager *defManager = CGameDefinitionManager::GetDefinitionManager();
          CCharString thingName((char *)szCreatureWeapons[selectedWeaponID]);
          int thingIndex = defManager ? defManager->GetDefGlobalIndexFromName(&thingName) : -1;
          CThing *thing = thingIndex > 0
              ? CreateThing(thingIndex, creature->GetPosition(), 0, 0, 0, (char *)"obj")
              : nullptr;

          if (!thing) {
            LogWarning("Unable to create %s for a creature", szCreatureWeapons[selectedWeaponID]);
          } else if (selectedCarrySlot != 2) {
            CCharString slotName((char *)szCarrySlots[selectedCarrySlot]);
            int index = defManager->GetDefGlobalIndexFromName(&slotName);
            if (!carry->IsCarrySlotFree(index)) {
              CThing *thingInSlot = carry->GetThingInCarrySlot(index);

              carry->RemoveThingInCarrySlot(index, true);
              if (thingInSlot)
                thingInSlot->Kill(0);
            }
            carry->AddThingInCarrySlot(thing, index, true);
          } else {
            creature->ClearQueuedActions();
            creature->FinishCurrentAction();
            CCreatureAction_PickUpGenericBox *genericBox = (CCreatureAction_PickUpGenericBox *)malloc(180);
            new (genericBox) CCreatureAction_PickUpGenericBox(genericBox, creature, thing);
            creature->SetCurrentAction((CTCBase *)genericBox);
          }
        }
        ImGui::SameLine();
        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_remove_thing", "Remove Thing")
                    .c_str())) {
          if (selectedCarrySlot != 2) {
            CGameDefinitionManager *defManager =
                CGameDefinitionManager::GetDefinitionManager();
            CCharString slotName((char *)szCarrySlots[selectedCarrySlot]);
            int index = defManager->GetDefGlobalIndexFromName(&slotName);
            CThing *thingInSlot = carry->GetThingInCarrySlot(index);

            if (!carry->IsCarrySlotFree(index)) {
              carry->RemoveThingInCarrySlot(index, true);
              if (thingInSlot)
                thingInSlot->Kill(0);
            }
          }
        }
        }
      }

      if (!hasCarryngTC) {
        ImGui::EndDisabled();
      }

      if (ImGui::CollapsingHeader(
              GetLang().ReadString("CrtData", "cd_wife", "Wife").c_str())) {
        CTCWife *wife = (CTCWife *)creature->GetTC(TCI_WIFE);

        if (ImGui::Button(GetLang()
                              .ReadString("CrtData", "cd_set_marryable",
                                          "Set As Marryable")
                              .c_str(),
                          {-FLT_MIN, 0})) {
          if (!creature->HasTC(TCI_WIFE)) {
            CCharString tcName((char *)"CTCWife");
            creature->AddTC(&tcName, 0, 0);
          }
        }

        if (!wife) {
          ImGui::BeginDisabled();
        }

        if (ImGui::Button(
                GetLang().ReadString("CrtData", "cd_marry", "Marry").c_str(),
                {-FLT_MIN, 0})) {
          wife->Marry(0);
        }

        bool isSexDisabled = creature->IsChild() && wife;

        if (isSexDisabled) {
          ImGui::BeginDisabled();
        }

        if (ImGui::Button(GetLang()
                              .ReadString("CrtData", "cd_have_sex", "Have Sex")
                              .c_str(),
                          {-FLT_MIN, 0})) {
          wife->HaveSex();
        }

        if (isSexDisabled) {
          ImGui::EndDisabled();
        }

        if (ImGui::Button(GetLang()
                              .ReadString("CrtData", "cd_divorce", "Divorce")
                              .c_str(),
                          {-FLT_MIN, 0})) {
          wife->Divorce();
        }

        if (!wife) {
          ImGui::EndDisabled();
        }
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Appearance", "ap_text", "Appearance")
                  .c_str())) {
        DrawCharacterModels(creature, false);
        DrawCustomModel(creature, window.customModelId, false);
        DrawAppearanceCollapse(creature);
      }
      ImGui::End();
    }
  }
}

void FableMenu::DrawCameraTab() {
  if (TheCamera) {
    ImGui::Checkbox(
        GetLang()
            .ReadString("Camera", "cam_set_position", "Set Camera Position")
            .c_str(),
        &m_bCustomCameraPos);
    ImGui::InputFloat3(
        GetLang().ReadString("Camera", "cam_xyz", "X | Y | Z").c_str(),
        &camPos.X);

    ImGui::Checkbox(
        GetLang().ReadString("Camera", "cam_set_fov", "Set FOV").c_str(),
        &m_bCustomCameraFOV);

    if (m_bCustomCameraFOV)
      ImGui::InputFloat(
          GetLang().ReadString("Camera", "cam_fov", "FOV").c_str(),
          &TheCamera->FOV);
    ImGui::Separator();
  }

  ImGui::Checkbox(
      GetLang().ReadString("Camera", "cam_free_camera", "Free Camera").c_str(),
      &ms_bFreeCam);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Camera", "cam_free_help",
      "Lets the camera move independently of the hero. The custom mode uses configurable controls; enable Set Camera Position if prompted.").c_str());
  if (ms_bFreeCam) {
    ImGui::Separator();
    if (!m_bCustomCameraPos)
      ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f),
                         GetLang()
                             .ReadString("Camera", "cam_warn_set_pos",
                                         "Check \"Set Camera Position\"!")
                             .c_str());

    ImGui::Text(GetLang()
                    .ReadString("Camera", "cam_free_type", "Free Camera Type")
                    .c_str());
    ImGui::Separator();
    ImGui::RadioButton(
        GetLang()
            .ReadString("Camera", "cam_custom", "Custom (Recommended)")
            .c_str(),
        &m_nFreeCameraMode, FREE_CAMERA_CUSTOM);
    ImGui::SameLine();
    ShowHelpMarker(
        GetLang()
            .ReadString("Camera", "cam_custom_help",
                        "A custom free camera implementation, uses NUMPAD keys "
                        "by default to move the camera. Mouse and key settings "
                        "can be changed in the Settings menu.")
            .c_str());
    ImGui::RadioButton(
        GetLang().ReadString("Camera", "cam_original", "Original").c_str(),
        &m_nFreeCameraMode, FREE_CAMERA_ORIGINAL);
    if (m_nFreeCameraMode == FREE_CAMERA_CUSTOM) {
      ImGui::Separator();
      ImGui::InputFloat(
          GetLang()
              .ReadString("Camera", "cam_speed", "Free Camera Speed")
              .c_str(),
          &m_fFreeCamSpeed);
    }

    ImGui::Separator();
  }

  if (ImGui::Button(GetLang()
                        .ReadString("Camera", "cam_teleport_player",
                                    "Teleport Player To Camera Location")
                        .c_str(),
                    {-FLT_MIN, 0})) {
    CPlayer *plr =
        CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
    if (plr) {
      CThing *t = plr->GetCharacterThing();
      *t->GetPosition() = TheCamera->pos;
    }
  }
}

void FableMenu::DrawWorldTab() {
  CPlayer *plr = CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
  CWorld *wrld = CMainGameComponent::Get()->GetWorld();
  if (wrld) {
    ImGui::Separator();
    ImGui::Text(
        GetLang().ReadString("World", "world_settings", "Settings").c_str());
    ImGui::Separator();
    bool *minimap = wrld->GetMinimap();
    if (ImGui::Checkbox(
            GetLang().ReadString("World", "world_minimap", "Minimap").c_str(),
            minimap))
      RememberToggle(RT_MINIMAP, *minimap);
    if (plr) {
      bool &enemies = *(bool *)((int)plr + 0x21B);
      ImGui::Checkbox(
          GetLang().ReadString("World", "world_kill_mode", "Kill Mode").c_str(),
          &enemies);
    }
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_enemy_god_mode", "Enemy God Mode")
                .c_str(),
            &NGlobalConsole::EnemyGodMode))
      RememberToggle(RT_ENEMY_GOD_MODE, NGlobalConsole::EnemyGodMode);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_enemy_god_help",
        "Makes enemies invulnerable. This can prevent combat or quest objectives from being completed.").c_str());
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_land_fishing", "Land Fishing")
                .c_str(),
            &fishingAnywhere)) {
      SetLandFishing(fishingAnywhere);
      RememberToggle(RT_LAND_FISHING, fishingAnywhere);
    }
    ImGui::Separator();
    if (WeatherControlAvailable() && ImGui::CollapsingHeader(
            GetLang().ReadString("World", "world_weather", "Weather").c_str())) {
      static int weatherModes[3] = {};
      const std::string labels[] = {
          GetLang().ReadString("World", "weather_rain", "Rain"),
          GetLang().ReadString("World", "weather_snow", "Snow"),
          GetLang().ReadString("World", "weather_mist", "Mist")};
      const std::string choices[] = {
          GetLang().ReadString("World", "weather_auto", "Automatic"),
          GetLang().ReadString("World", "weather_off", "Off"),
          GetLang().ReadString("World", "weather_on", "On")};
      ShowHelpMarker(GetLang().ReadString("World", "weather_modes_help",
          "Automatic lets the game control this weather effect. Off and On override it; each effect can be controlled separately.").c_str());
      for (int i = 0; i < 3; ++i) {
        ImGui::PushID(i);
        if (ImGui::BeginCombo(labels[i].c_str(), choices[weatherModes[i]].c_str())) {
          for (int j = 0; j < 3; ++j) {
            if (ImGui::Selectable(choices[j].c_str(), weatherModes[i] == j)) {
              weatherModes[i] = j;
              SetWeatherMode(i, j);
            }
          }
          ImGui::EndCombo();
        }
        ImGui::PopID();
      }
    }
  }
  if (wrld) {
    if (ImGui::CollapsingHeader(
            GetLang().ReadString("World", "world_time", "Time").c_str())) {
      int time = *(int *)((int)wrld + 28);
      if (time) {
        float &timeStep = *(float *)((int)time + 16);
        float &curTime = *(float *)((int)time + 8);
        char displayTime[6];
        FormatGameTime(curTime, displayTime);
        ImGui::Text("%s: %s",
                    GetLang().ReadString("World", "world_current_time", "Current time").c_str(),
                    displayTime);

        ImGui::SliderFloat(
            GetLang()
                .ReadString("World", "world_time_step", "Time Step")
                .c_str(),
            &timeStep, 0.001f, 1.0f);
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("World", "world_time_step_help",
            "Controls how quickly game time advances. Freeze time stops the clock regardless of this value.").c_str());
        ImGui::Checkbox(
            GetLang().ReadString("World", "world_set_time", "Freeze time").c_str(),
            &ms_bChangeTime);
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString(
            "World", "world_freeze_help",
            "Stops the clock. Turn off to resume time.").c_str());
        if (ms_bChangeTime) {
          ImGui::SliderFloat(
              GetLang()
                  .ReadString("World", "world_time_value", "Time##set")
                  .c_str(),
              &curTime, 0.0, 1.0f);
        }

        if (ImGui::Button(GetLang().ReadString("World", "world_midnight", "Midnight (00:00)").c_str()))
          curTime = GameTimeFromMinutes(0);
        ImGui::SameLine();
        if (ImGui::Button(GetLang().ReadString("World", "world_morning", "Morning (06:00)").c_str()))
          curTime = GameTimeFromMinutes(360);
        if (ImGui::Button(GetLang().ReadString("World", "world_noon", "Noon (12:00)").c_str()))
          curTime = GameTimeFromMinutes(720);
        ImGui::SameLine();
        if (ImGui::Button(GetLang().ReadString("World", "world_evening", "Evening (18:00)").c_str()))
          curTime = GameTimeFromMinutes(1080);

        static char manualTime[16] = "12:00";
        static bool invalidTime = false;
        ImGui::SetNextItemWidth(100.0f);
        bool enter = ImGui::InputText(
            GetLang().ReadString("World", "world_manual_time", "Time (HH:MM)").c_str(),
            manualTime, IM_ARRAYSIZE(manualTime), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (ImGui::Button(GetLang().ReadString("World", "world_apply_time", "Apply##time").c_str()) || enter) {
          int minutes;
          invalidTime = !ParseGameTime(manualTime, minutes);
          if (!invalidTime)
            curTime = GameTimeFromMinutes(minutes);
        }
        if (invalidTime)
          ImGui::TextUnformatted(GetLang().ReadString(
              "World", "world_invalid_time", "Enter a time from 00:00 to 23:59.").c_str());
      }
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang().ReadString("World", "world_region", "Region").c_str())) {
    static int hspID = 0;
    static char hspName[256] = {};
    static bool manualInput = false;

    bool &quest_regions = *(bool *)(0x1375741);
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_quest_regions", "Quest Regions")
                .c_str(),
            &quest_regions))
      RememberToggle(RT_QUEST_REGIONS, quest_regions);
    if (ImGui::Checkbox(GetLang()
                            .ReadString("World", "world_disable_bounds",
                                        "Disable Region Bounds")
                            .c_str(),
                        &disableRegionBounds)) {
      SetRegionBoundsDisabled(disableRegionBounds);
      RememberToggle(RT_NO_REGION_BOUNDS, disableRegionBounds);
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_bounds_help",
        "Disables region boundary checks. You may reach unfinished or unloaded areas and become stuck.").c_str());
    ImGui::Separator();
    if (m_bForceLoadRegion) {
      ImGui::BeginDisabled();
    }
    ImGui::Text(GetLang()
                    .ReadString("World", "world_hero_spawn", "Hero Spawn Point")
                    .c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_spawn_help",
        "Teleport moves the hero to the selected spawn point. Manual input expects the game's internal spawn-point name; invalid or unsuitable destinations can leave the hero stuck.").c_str());
    if (!manualInput) {
      std::string currentDisplay = szHolySites[hspID];
      auto result = findValue(holysites_dir, szHolySites[hspID]);
      if (!isPairEmpty(result)) {
        currentDisplay = result.second.translate;
      }

      if (ImGui::BeginCombo("##hsplist", currentDisplay.c_str())) {
        for (int n = 0; n < IM_ARRAYSIZE(szHolySites); n++) {
          std::string displayText = szHolySites[n];
          auto result2 = findValue(holysites_dir, szHolySites[n]);
          if (!isPairEmpty(result2)) {
            displayText = result2.second.translate;
          }

          bool is_selected = (hspID == n);
          if (ImGui::Selectable(displayText.c_str(), is_selected))
            hspID = n;
          if (is_selected)
            ImGui::SetItemDefaultFocus();
        }

        ImGui::EndCombo();
      }
    } else {
      ImGui::InputText("##hspname", hspName, sizeof(hspName));
    }
    ImGui::Checkbox(
        GetLang()
            .ReadString("World", "world_manual_input", "Manual Input")
            .c_str(),
        &manualInput);
    if (ImGui::Button(
            GetLang().ReadString("World", "world_teleport", "Teleport").c_str(),
            {-FLT_MIN, 0})) {
      if (ms_bSlowmotion) {
        wrld->GetBulletTime()->m_bActive = 0;
      }

      CCharString hsp_name(manualInput ? hspName : (char *)szHolySites[hspID]);
      wrld->TeleportHeroToHSP(&hsp_name);
    }
    if (m_bForceLoadRegion) {
      ImGui::EndDisabled();
    }
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_reload_region",
                                      "Reload Current Region")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      CWorldMap *map = CThing::GetWorldMap();
      map->ReloadCurrentRegion();
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("World", "world_particles", "Particles")
              .c_str())) {
    ImGui::TextWrapped(
        GetLang()
            .ReadString("World", "world_particles_help",
                        "Particle list is available in Help menu.")
            .c_str());
    static CVector particlePosition = {};
    static char particleName[512];
    static int attachType = -1;
    static bool isTemporaryParticle;
    static bool attachParticleToCamera;
    static bool particleNameError;

    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_enable_particles", "Enable Particles")
                .c_str(),
            &NGlobalConsole::EnableParticles))
      RememberToggle(RT_PARTICLES, NGlobalConsole::EnableParticles);
    ImGui::InputText(
        GetLang()
            .ReadString("World", "world_particle_name", "Particle Name")
            .c_str(),
        particleName, sizeof(particleName));
    ImGui::InputFloat3(
        GetLang()
            .ReadString("World", "world_particle_position", "Particle Position")
            .c_str(),
        &particlePosition.X);
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_particle_get_pos",
                                      "Get Player Position")
                          .c_str())) {
      CThing *playerCharacter = CMainGameComponent::Get()
                                    ->GetPlayerManager()
                                    ->GetMainPlayer()
                                    ->GetCharacterThing();
      particlePosition = *playerCharacter->GetPosition();
    }
    ImGui::RadioButton(
        GetLang()
            .ReadString("World", "world_attach_default", "Default")
            .c_str(),
        &attachType, -1);
    ImGui::SameLine();
    ImGui::RadioButton(
        GetLang()
            .ReadString("World", "world_attach_camera", "Attach To Camera")
            .c_str(),
        &attachType, 0);
    ImGui::SameLine();
    ImGui::RadioButton(
        GetLang()
            .ReadString("World", "world_attach_body", "Attach To Body")
            .c_str(),
        &attachType, 1);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_particle_attach_help",
        "Default creates the effect at the coordinates; the other options attach it to the camera or hero. Clear Attachments detaches effects; Destroy All removes effects created here.").c_str());

    if (ms_bDisableCreateParticle)
      ImGui::BeginDisabled();

    if (ImGui::Button(
            GetLang()
                .ReadString("World", "world_create_particle", "Create Particle")
                .c_str(),
            {-FLT_MIN, 0})) {
      CCharString ccstrParticle(particleName);
      CParticleEmitterDatabase *emitterDatabase =
          CParticleEmitterDatabase::Get();
      int partId =
          emitterDatabase->GetEmitterTemplateHandleFromName(&ccstrParticle);

      if (partId <= 0) {
        particleNameError = true;
      } else {
        if (particleNameError) {
          particleNameError = false;
        }

        CThing *particleThing =
            CTCDParticleEmitter::Create(partId, &particlePosition, false);
        m_vCreatedParticles.push_back(particleThing);

        if (attachType != -1) {
          CTCDParticleEmitter *particleEmitter =
              (CTCDParticleEmitter *)particleThing->GetTC(TCI_PARTICLE_EMITTER);

          if (attachType == 0) {
            particleEmitter->AttachToCamera(8, 0.0);
          } else if (attachType == 1) {
            CThing *playerCharacter = CMainGameComponent::Get()
                                          ->GetPlayerManager()
                                          ->GetMainPlayer()
                                          ->GetCharacterThing();
            if (playerCharacter) {
              CCharString name("body");
              particleEmitter->AttachToThing(playerCharacter, 10, &name, 0,
                                             0.0);
            }
          }

          m_vAttachedParticles.push_back(particleThing);
        }
      }
    }

    if (particleNameError) {
      ImGui::Text(GetLang()
                      .ReadString("World", "world_particle_error",
                                  "Error: Undefined particle name")
                      .c_str());
    }

    if (ms_bDisableCreateParticle)
      ImGui::EndDisabled();

    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_clear_attachments",
                                      "Clear Attachments")
                          .c_str(),
                      {140, 25})) {
      for (auto attachedParticle : m_vAttachedParticles) {
        if (attachedParticle->isThingAlive()) {
          if (attachedParticle->HasTC(TCI_PARTICLE_EMITTER)) {
            CTCDParticleEmitter *attached =
                (CTCDParticleEmitter *)attachedParticle->GetTC(
                    TCI_PARTICLE_EMITTER);
            attached->ClearAttachments();
          }
        }
      }
      m_vAttachedParticles.clear();
    }
    ImGui::SameLine();
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_destroy_particles",
                                      "Destroy All Created Particles")
                          .c_str(),
                      {260, 25})) {
      for (auto thing : m_vCreatedParticles) {
        if (thing->isThingAlive()) {
          thing->Kill(false);
        }
      }
      m_vCreatedParticles.clear();
      m_vAttachedParticles.clear();
    }
  }
}

void FableMenu::DrawQuestTab() {
  if (!CQuestManager::Get())
    return;

  CQuestManager *q = CQuestManager::Get();

  ImGui::TextWrapped(
      GetLang()
          .ReadString(
              "Quest", "quest_note",
              "NOTE: Quest changes might break your savegame! To be safe, do "
              "any quest changes on a backup/alternative save.")
          .c_str());

  static char scriptName[256] = {};
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Quest", "quest_status_control", "Status Control")
              .c_str())) {
    ImGui::Text(
        GetLang().ReadString("Quest", "quest_name", "Quest Name").c_str());
    static bool writeName = false;

    ImGui::PushItemWidth(-FLT_MIN);

    if (!writeName) {
      std::string currentQuest = scriptName;
      auto current = findValue(quests_dir, currentQuest);
      if (!isPairEmpty(current)) {
        currentQuest = current.second.translate;
      }

      if (ImGui::BeginCombo("#qststatus", currentQuest.c_str())) {
        for (int n = 0; n < IM_ARRAYSIZE(szBuiltInQuests); n++) {
          std::string displayText = szBuiltInQuests[n];
          auto result = getById(quests_dir, n);
          if (!isPairEmpty(result)) {
            displayText = result.second.translate;
          }

          bool is_selected = (strcmp(scriptName, szBuiltInQuests[n]) == 0);
          ImGui::PushID(n);
          if (ImGui::Selectable(displayText.c_str(), is_selected))
            sprintf(scriptName, szBuiltInQuests[n]);
          ImGui::PopID();
          if (is_selected)
            ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      }
    } else {
      ImGui::InputText("##quest", scriptName, sizeof(scriptName));
    }
    ImGui::Checkbox(
        GetLang()
            .ReadString("Quest", "quest_manual_input", "Manual Input")
            .c_str(),
        &writeName);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Quest", "quest_manual_help",
        "Manual input expects the quest's internal script name, not its displayed title. Activating or deactivating quests can break progress; use a backup save.").c_str());

    ImGui::PopItemWidth();

    if (strlen(scriptName) > 0) {
      if (ImGui::Button(GetLang()
                            .ReadString("Quest", "quest_activate", "Activate")
                            .c_str(),
                        {-FLT_MIN, 0})) {
        CCharString str(scriptName);
        if (q->IsQuestActive(&str)) {
          Notifications->SetNotificationTime(2500);
          Notifications->PushNotification(
              GetLang()
                  .ReadString("Quest", "quest_already_active",
                              "Quest \"%s\" is already active!")
                  .c_str(),
              scriptName);
        } else {
          if (q->ActivateQuest(&str, false, true)) {
            Notifications->SetNotificationTime(2500);
            Notifications->PushNotification(
                GetLang()
                    .ReadString("Quest", "quest_activated",
                                "Quest \"%s\" activated!")
                    .c_str(),
                scriptName);
          } else {
            Notifications->SetNotificationTime(2500);
            Notifications->PushNotification(
                GetLang()
                    .ReadString("Quest", "quest_failed",
                                "Failed to activate quest \"%s\"!")
                    .c_str(),
                scriptName);
          }
        }
      }
      if (ImGui::Button(
              GetLang()
                  .ReadString("Quest", "quest_deactivate", "Deactivate")
                  .c_str(),
              {-FLT_MIN, 0})) {
        CCharString str(scriptName);
        if (!q->IsQuestActive(&str)) {
          Notifications->SetNotificationTime(2500);
          Notifications->PushNotification(
              GetLang()
                  .ReadString("Quest", "quest_not_active",
                              "Quest \"%s\" is not active!")
                  .c_str(),
              scriptName);
        } else {
          q->DeactivateQuest(&str, 0);
          Notifications->SetNotificationTime(2500);
          Notifications->PushNotification(
              GetLang()
                  .ReadString("Quest", "quest_deactivated",
                              "Quest \"%s\" deactivated!")
                  .c_str(),
              scriptName);
        }
      }
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Tweaks", "quest_active", "Active Quests")
              .c_str())) {
    static bool coreQuest = false;
    static bool optionalQuests = false;
    static bool scriptQuests = false;
    static bool localizedQuests = false;

    ImGui::Checkbox(
        GetLang().ReadString("Tweaks", "quest_core", "Core Quests").c_str(),
        &coreQuest);
    ImGui::SameLine();
    ImGui::Checkbox(
        GetLang()
            .ReadString("Tweaks", "quest_optional", "Optional Quests")
            .c_str(),
        &optionalQuests);
    ImGui::SameLine();
    ImGui::Checkbox(
        GetLang().ReadString("Tweaks", "quest_scripts", "Scripts").c_str(),
        &scriptQuests);
    ImGui::SameLine();
    ImGui::Checkbox(
        GetLang()
            .ReadString("Tweaks", "quest_localize", "Localize Names")
            .c_str(),
        &localizedQuests);

    ImGui::BeginChild("#qlist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);
    for (int i = 0; i < IM_ARRAYSIZE(szBuiltInQuests); i++) {
      CCharString quest_name((char *)szBuiltInQuests[i]);
      const char *localizedName = "NONAME_QUEST";

      if (q->IsQuestActive(&quest_name)) {
        CThing *cardThing = q->GetActiveQuestCardFromScriptName(&quest_name);
        bool isScript = !cardThing;

        if (isScript && !scriptQuests) {
          continue;
        }

        if (!isScript) {
          CTCQuestCard *card = (CTCQuestCard *)cardThing->GetTC(TCI_QUEST_CARD);

          if (localizedQuests) {
            CWideString name;
            card->GetQuestName(&name);
            localizedName = GetUTF8String(name.GetWideStringData());
          }

          if (coreQuest || optionalQuests) {
            bool isCore = (coreQuest && card->IsRouteToAppearOnMinimap());
            bool isOptional = (optionalQuests && card->IsOptional());

            if (!isCore && !isOptional) {
              continue;
            }
          }
        }

        if (localizedQuests && !isScript) {
          if (strcmp(localizedName, "NONAME_QUEST") == 0) {
            continue;
          }

          ImGui::LabelText("", localizedName);
        } else {
          auto result = getById(quests_dir, i);
          ImGui::LabelText("", "%s", isPairEmpty(result)
                                   ? szBuiltInQuests[i]
                                   : result.second.translate.c_str());
        }
        ImGui::SameLine();
        ImGui::PushID(i);
        if (ImGui::Button(
                GetLang()
                    .ReadString("Tweaks", "quest_btn_deactivate", "Deactivate")
                    .c_str())) {
          q->DeactivateQuest(&quest_name, 0);
        }
        if (cardThing) {
          ImGui::SameLine();
          if (ImGui::Button(
                  GetLang()
                      .ReadString("Tweaks", "quest_btn_complete", "Complete")
                      .c_str())) {
            CTCQuestCard *card =
                (CTCQuestCard *)cardThing->GetTC(TCI_QUEST_CARD);
            q->SetQuestAsCompleted(&quest_name, 0, 0, 0);
          }
        }
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
#ifdef _DEBUG
    if (disabledQuestOwner && disabledQuestOwner != q) {
      disabledQuestNames.clear();
      disabledQuestOwner = nullptr;
    }
    std::vector<std::string> activeQuestNames;
    const bool capturedActiveQuests = q->GetActiveQuestNames(activeQuestNames);
    if ((!capturedActiveQuests || !activeQuestNames.empty()) &&
        ImGui::Button(GetLang()
                          .ReadString("Tweaks", "quest_deactivate_all", "Deactivate All")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      if (capturedActiveQuests && !activeQuestNames.empty()) {
        for (const auto &name : activeQuestNames) {
          if (std::find(disabledQuestNames.begin(), disabledQuestNames.end(), name) ==
              disabledQuestNames.end())
            disabledQuestNames.push_back(name);
        }
        disabledQuestOwner = q;
        q->DeactivateAllQuests();
        Notifications->SetNotificationTime(2500);
        Notifications->PushNotification(
            GetLang()
                .ReadString("Tweaks", "quest_all_deactivated", "All quests deactivated! (%d)")
                .c_str(),
            static_cast<int>(activeQuestNames.size()));
      } else {
        Notifications->SetNotificationTime(2500);
        Notifications->PushNotification(
            "%s", GetLang()
                      .ReadString("Tweaks", "quest_snapshot_failed",
                                  "Could not capture active quests; nothing was deactivated.")
                      .c_str());
      }
    }
    if (!disabledQuestNames.empty() &&
        ImGui::Button(GetLang()
                          .ReadString("Tweaks", "quest_restore_all", "Restore Deactivated")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      std::vector<std::string> failed;
      int restored = 0;
      for (const auto &name : disabledQuestNames) {
        CCharString questName(const_cast<char *>(name.c_str()));
        if (q->IsQuestActive(&questName))
          continue;
        if (q->ActivateQuest(&questName, false, true))
          ++restored;
        else
          failed.push_back(name);
      }
      disabledQuestNames.swap(failed);
      if (disabledQuestNames.empty())
        disabledQuestOwner = nullptr;
      Notifications->SetNotificationTime(3500);
      Notifications->PushNotification(
          GetLang().ReadString("Tweaks", "quest_restore_result", "Restored: %d; failed: %d").c_str(),
          restored, static_cast<int>(disabledQuestNames.size()));
    }
#endif
  }

  if (ImGui::CollapsingHeader(
          GetLang().ReadString("Tweaks", "tweaks_text", "Tweaks").c_str())) {
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("Tweaks", "quest_no_bg_limit", "No Bodyguards Limit")
                .c_str(),
            &m_bNoBodyGuardsLimit))
      RememberToggle(RT_NO_BODYGUARDS_LIMIT, m_bNoBodyGuardsLimit);
    ImGui::SameLine();
    ShowHelpMarker(
        GetLang()
            .ReadString("Tweaks", "quest_bg_help",
                        "Allows to hire all bodyguards. Default limit is 2.")
            .c_str());
    if (ImGui::Checkbox(GetLang()
                            .ReadString("Tweaks", "quest_lock_region",
                                        "Locking Leave Quest Region")
                            .c_str(),
                        &NGlobalConsole::GEnableRegionLockingSaveSystem))
      RememberToggle(RT_REGION_LOCKING, NGlobalConsole::GEnableRegionLockingSaveSystem);
  }
}

void FableMenu::DrawMiscTab() {
  CWorld *wrld = CMainGameComponent::Get()->GetWorld();
  ImGui::Separator();
  ImGui::Text(GetLang().ReadString("Misc", "misc_time_header", "Time").c_str());
  ImGui::Separator();

  if (wrld) {
    CBulletTimeManager *time = wrld->GetBulletTime();
    if (time) {
      if (ImGui::Checkbox(
              GetLang()
                  .ReadString("Misc", "misc_slowmotion", "Slowmotion")
                  .c_str(),
              &time->m_bActive)) {
        ms_bSlowmotion = time->m_bActive;
      }
    }
  }

  ImGui::Checkbox(
      GetLang().ReadString("Misc", "misc_update_ai", "Update AI").c_str(),
      &NGlobalConsole::EnableUpdateAI);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Misc", "misc_update_ai_help",
      "Controls the game's AI updates. Disabling them can stop characters from responding or acting and may interrupt quests.").c_str());
  ImGui::Checkbox(
      GetLang()
          .ReadString("Misc", "misc_update_objects", "Update Objects")
          .c_str(),
      &NGlobalConsole::EnableUpdateObjects);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Misc", "misc_update_objects_help",
      "Controls game object updates. Disabling them can interrupt object behavior and scripted events.").c_str());

  static bool enableShortMelee = 0;
  if (ImGui::Checkbox(
          GetLang()
              .ReadString("Misc", "misc_creature_decay", "Dead Creature Decay")
              .c_str(),
          &creatureDecay)) {
    SetCreatureDecay(creatureDecay);
    RememberToggle(RT_CREATURE_DECAY, creatureDecay);
  }
  ImGui::Separator();
  ImGui::Text(GetLang().ReadString("Misc", "misc_hero", "Hero").c_str());
  ImGui::Separator();

  if (ImGui::Checkbox(
          GetLang().ReadString("Misc", "misc_hero_god", "Hero God Mode").c_str(),
          &NGlobalConsole::HeroGodMode))
    RememberToggle(RT_HERO_GOD_MODE, NGlobalConsole::HeroGodMode);
  if (ImGui::Checkbox(GetLang()
                          .ReadString("Misc", "misc_hero_jump", "Enable Hero Jump")
                          .c_str(),
                      &NGlobalConsole::EnableHeroJump))
    RememberToggle(RT_HERO_JUMP, NGlobalConsole::EnableHeroJump);
  char jumpDesc[256];
  sprintf(jumpDesc,
          GetLang()
              .ReadString("Misc", "misc_help_jump",
                          "Jump action assigned to \"%s\" button. Jump key and "
                          "others can be changed in settings menu.")
              .c_str(),
          eKeyboardMan::KeyToString(SettingsMgr->iHeroJumpKey));
  ImGui::SameLine();
  ShowHelpMarker(jumpDesc);
  if (ImGui::Checkbox(
          GetLang()
              .ReadString("Misc", "misc_hero_sprint", "Enable Hero Sprint")
              .c_str(),
          &NGlobalConsole::EnableHeroSprint))
    RememberToggle(RT_HERO_SPRINT, NGlobalConsole::EnableHeroSprint);

  ImGui::Separator();
  ImGui::Text(GetLang().ReadString("Misc", "misc_display", "Display").c_str());
  ImGui::Separator();

  if (ImGui::Checkbox(
          GetLang().ReadString("Misc", "misc_display_hud", "Display HUD").c_str(),
          &GetHud()->m_bDisplay))
    RememberToggle(RT_DISPLAY_HUD, GetHud()->m_bDisplay);
  if (ImGui::Checkbox(GetLang()
                          .ReadString("Misc", "misc_hide_autosave",
                                      "Hide Auto Save Progress")
                          .c_str(),
                      &FGlobals::GDoNotCallStartAutoSaveProgress)) {
    SetHideAutoSave(FGlobals::GDoNotCallStartAutoSaveProgress);
    RememberToggle(RT_HIDE_AUTOSAVE, FGlobals::GDoNotCallStartAutoSaveProgress);
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Misc", "misc_autosave_help",
      "Hides the auto-save progress display; it does not turn off automatic saving.").c_str());

  ImGui::Separator();
  ImGui::Text(GetLang().ReadString("Misc", "misc_cheats", "Cheats").c_str());
  ImGui::Separator();
  if (ImGui::Checkbox(GetLang()
                          .ReadString("Misc", "misc_inf_health", "Infinite Health")
                          .c_str(),
                      &m_bGodMode))
    RememberToggle(RT_INFINITE_HEALTH, m_bGodMode);
  if (ImGui::Checkbox(
          GetLang().ReadString("Misc", "misc_inf_will", "Infinite Will").c_str(),
          &m_bInfiniteWill))
    RememberToggle(RT_INFINITE_WILL, m_bInfiniteWill);

  ImGui::Separator();
  ImGui::Text(GetLang().ReadString("Misc", "misc_console", "Console").c_str());
  ImGui::Separator();
  ImGui::InputFloat(
      GetLang()
          .ReadString("Misc", "misc_trading_mult", "Trading Price Multiplier")
          .c_str(),
      CTCAIScratchPad::TradingPriceMult);

  if (ImGui::InputInt(
          GetLang()
              .ReadString("Misc", "misc_fade_dist", "Primitive Fade Distance")
              .c_str(),
          &NGlobalConsole::PrimitiveFadeDistance)) {
    NGlobalConsole::ForcePrimitiveFadeDistance =
        (NGlobalConsole::PrimitiveFadeDistance > 0);
  }
  ImGui::InputFloat(
      GetLang()
          .ReadString("Misc", "misc_speed_mult", "Override Speed Multiplier")
          .c_str(),
      &NGlobalConsole::ConsoleOverrideMultiplier);
#ifdef _DEBUG
  ImGui::Checkbox("Debug Stress Test", &NGlobalConsole::GCombatStressTestDebug);
  ImGui::Separator();
  ImGui::Text("Debug");
  ImGui::Separator();
  if (TheCamera) {
    ImGui::Text("Camera: 0x%X", TheCamera);
  }
  if (wrld) {
    ImGui::Text("World Pointer: 0x%X", wrld);
    ImGui::Text("Game Component Pointer: 0x%X", CMainGameComponent::Get());
    ImGui::Text("Weather Settings: 0x%X", WeatherSettings);
  }

  CPlayer *plr = CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
  if (plr) {
    CThing *t = plr->GetCharacterThing();
    ImGui::Text("Player Stats: 0x%X", t->GetTC(TCI_HERO_STATS));
    ImGui::Text("Player Morph: 0x%X\n", t->GetTC(TCI_APPEARANCE_MORPH));
    ImGui::Text("Player Experience: 0x%X\n", t->GetTC(TCI_HERO_EXPERIENCE));
    ImGui::Text("Player Thing: 0x%X\n", t);
    ImGui::Text("Player Physics: 0x%X\n", t->GetTC(TCI_PHYSICS));
    ImGui::Text("Player: 0x%X\n", plr);
    ImGui::Text("Draw: 0x%X\n", t->GetTC(TCI_GRAPHIC_APPEARANCE_NEW));
    ImGui::Text("Script Manager: 0x%X\n", wrld->GetScriptInfoManager());
  }
#endif
}

void FableMenu::DrawSettings() {
  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(GetLang().ReadString("Settings", "stn_text", "Settings").c_str(),
               &m_bSubmenuActive[SM_Settings]);

  static int settingID = 0;
  // read every frame so a language switch shows up at once
  const std::string settingNames[] = {
      GetLang().ReadString("Settings", "stn_menu", "Menu"),
      GetLang().ReadString("Settings", "stn_ini", "INI"),
      GetLang().ReadString("Settings", "stn_keys", "Keys"),
      GetLang().ReadString("Settings", "stn_mouse", "Mouse")};

  enum eSettings { MENU, INI, KEYS, MOUSE };

  ImGui::BeginChild("##settings", {12 * ImGui::GetFontSize(), 0}, true);

  for (int n = 0; n < IM_ARRAYSIZE(settingNames); n++) {
    bool is_selected = (settingID == n);
    if (ImGui::Selectable(settingNames[n].c_str(), is_selected))
      settingID = n;
    if (is_selected)
      ImGui::SetItemDefaultFocus();
  }

  ImGui::EndChild();

  ImGui::SameLine();
  ImGui::BeginChild("##content", {0, -ImGui::GetFrameHeightWithSpacing()});

  switch (settingID) {
  case MENU:
    ImGui::TextWrapped(
        GetLang()
            .ReadString("MenuMain", "stn_menu_text",
                        "All user settings are saved to FableMenu\\user.ini.")
            .c_str());
    ImGui::Text(GetLang()
                    .ReadString("MenuMain", "stn_menu_scale", "Menu Scale")
                    .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::InputFloat("##", &SettingsMgr->fMenuScale);
    ImGui::PopItemWidth();

    {
      const std::string colors[] = {
          GetLang().ReadString("MenuMain", "stn_color_gold", "Gold"),
          GetLang().ReadString("MenuMain", "stn_color_blue", "Blue"),
          GetLang().ReadString("MenuMain", "stn_color_green", "Green"),
          GetLang().ReadString("MenuMain", "stn_color_purple", "Purple"),
          GetLang().ReadString("MenuMain", "stn_color_custom", "Custom")};
      ImGui::Text(GetLang().ReadString("MenuMain", "stn_menu_color", "Menu Color").c_str());
      ImGui::PushItemWidth(-FLT_MIN);
      if (ImGui::BeginCombo("##menu_color", colors[SettingsMgr->iMenuColor].c_str())) {
        for (int i = 0; i < IM_ARRAYSIZE(colors); i++) {
          const bool selected = SettingsMgr->iMenuColor == i;
          if (ImGui::Selectable(colors[i].c_str(), selected)) {
            SettingsMgr->iMenuColor = i;
            GUIImplementationDX9::ApplyMenuColor();
          }
          if (selected)
            ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      }
      ImGui::PopItemWidth();
      if (SettingsMgr->iMenuColor == 4 &&
          ImGui::ColorEdit3(GetLang().ReadString("MenuMain", "stn_custom_color", "Custom Color").c_str(),
                            SettingsMgr->customMenuColor, ImGuiColorEditFlags_DisplayHex))
        GUIImplementationDX9::ApplyMenuColor();
      }

    ImGui::Text(GetLang()
                    .ReadString("MenuMain", "stn_menu_language", "Language")
                    .c_str());
    {
      // the folders are only listed when the list is opened
      static std::vector<eLanguageInfo> languages;
      static bool listOpen = false;

      ImGui::PushItemWidth(-FLT_MIN);
      if (ImGui::BeginCombo("##language", GetLang().Name().c_str())) {
        if (!listOpen)
          languages = FindLanguages();
        listOpen = true;
        for (const auto &language : languages) {
          bool is_selected = (GetLang().Code() == language.code);
          if (ImGui::Selectable(language.name.c_str(), is_selected) &&
              !is_selected) {
            SettingsMgr->language = language.code;
            SettingsMgr->SaveLanguage();
            GetLang().SetLanguage(language.code);
            LoadAllDictionaries();
          }
          if (is_selected)
            ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      } else
        listOpen = false;
      ImGui::PopItemWidth();
    }
    ImGui::Separator();
    if (ImGui::Checkbox(GetLang()
                            .ReadString("MenuMain", "stn_remember_toggles",
                                        "Remember Toggles")
                            .c_str(),
                        &SettingsMgr->bRememberToggles)) {
      SettingsMgr->SaveRememberToggles();
      if (SettingsMgr->bRememberToggles)
        RememberCurrentToggles();
    }
    ImGui::SameLine();
    ShowHelpMarker(
        GetLang()
            .ReadString("MenuMain", "stn_remember_toggles_help",
                        "Keeps hero cheats, game tweaks, enemy god mode, "
                        "particles, quest region options, and a hidden HUD or "
                        "minimap between launches. They are restored once a "
                        "game is loaded. Options of a single creature or "
                        "object are not kept.")
            .c_str());
    break;
  case INI: {
    ImGui::TextWrapped(
        GetLang()
            .ReadString("INI", "stn_ini_text",
                        "Window, update rate and slow motion settings require a restart. "
                        "The detailed log applies when saved.")
            .c_str());
    ImGui::LabelText(
        "##", GetLang().ReadString("INI", "stn_ini_core", "Core").c_str());
    ImGui::Separator();
    ImGui::Checkbox(
        GetLang()
            .ReadString("INI", "stn_ini_slowmotion",
                        "Slowmotion Spell/Effect Affects Everything")
            .c_str(),
        &SettingsMgr->bSlowMotionEffectsEverything);
    ImGui::Checkbox(GetLang()
                        .ReadString("INI", "stn_ini_windowed", "Windowed Mode")
                        .c_str(),
                    &SettingsMgr->bUseBuiltInWindowedMode);
    ImGui::Checkbox(
        GetLang().ReadString("INI", "stn_ini_detailed_log", "Detailed Log").c_str(),
        &SettingsMgr->bDetailedLog);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("INI", "stn_ini_detailed_log_help",
        "Writes additional diagnostic messages to FableMenu.log. Applies when settings are saved and can make the log grow faster.").c_str());

    const auto positiveInput = [](const std::string &label, int &setting) {
      int value = setting;
      if (ImGui::InputInt(label.c_str(), &value, 0) && value > 0)
        setting = value;
    };

    ImGui::PushItemWidth(8 * ImGui::GetFontSize());
    positiveInput(
        GetLang().ReadString("INI", "stn_ini_window_width", "Window Width"),
        SettingsMgr->iDefaultX);
    positiveInput(
        GetLang().ReadString("INI", "stn_ini_window_height", "Window Height"),
        SettingsMgr->iDefaultY);
    positiveInput(
        GetLang().ReadString("INI", "stn_ini_update_fps", "Game Update Rate (FPS)"),
        SettingsMgr->iOverwriteConstantFPS);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("INI", "stn_ini_update_help",
        "Sets the game's update rate, not just the display frame rate. Changes require saving and restarting; unusual values may affect gameplay.").c_str());
    ImGui::PopItemWidth();
    break;
  }
  case KEYS:
    if (m_bPressingKey)
      ImGui::TextColored(
          ImVec4(0.f, 1.f, 0.3f, 1.f),
          GetLang()
              .ReadString("Keys", "keys_press_key", "Press a key!")
              .c_str());

    if (ImGui::Button(GetLang()
                          .ReadString("Keys", "keys_reset_btn", "Reset Keys")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      SettingsMgr->ResetKeys();
      Notifications->SetNotificationTime(2500);
      Notifications->PushNotification(
          GetLang()
              .ReadString("Keys", "keys_reset_notification",
                          "Keys reset! Remember to save.")
              .c_str());
    }

    ImGui::Separator();
    ImGui::LabelText("##",
                     GetLang().ReadString("Keys", "keys_core", "Core").c_str());
    ImGui::Separator();
    KeyBind(&SettingsMgr->iMenuOpenKey,
            GetLang()
                .ReadString("Keys", "keys_open_close", "Open/Close Menu")
                .c_str(),
            "menu");
    ImGui::Separator();
    ImGui::LabelText(
        "##", GetLang().ReadString("Keys", "keys_camera", "Camera").c_str());
    ImGui::Separator();

    KeyBind(&SettingsMgr->iFreeCameraKeyForward,
            GetLang().ReadString("Keys", "keys_forward", "Forward").c_str(),
            "x_plus");
    KeyBind(&SettingsMgr->iFreeCameraKeyBack,
            GetLang().ReadString("Keys", "keys_back", "Bacj").c_str(),
            "x_minus");
    KeyBind(&SettingsMgr->iFreeCameraKeyLeft,
            GetLang().ReadString("Keys", "keys_left", "Left").c_str(),
            "y_plus");
    KeyBind(&SettingsMgr->iFreeCameraKeyRight,
            GetLang().ReadString("Keys", "keys_right", "Right").c_str(),
            "y_minus");
    KeyBind(&SettingsMgr->iFreeCameraKeyUp,
            GetLang().ReadString("Keys", "keys_up", "Up").c_str(), "z_plus");
    KeyBind(&SettingsMgr->iFreeCameraKeyDown,
            GetLang().ReadString("Keys", "keys_down", "Down").c_str(),
            "z_minus");

    ImGui::Separator();
    ImGui::LabelText(
        "##", GetLang()
                  .ReadString("Keys", "keys_actions_keys", "Actions Keys")
                  .c_str());
    ImGui::Separator();
    GameKeyBind(&SettingsMgr->iHeroJumpKey,
                GetLang().ReadString("Keys", "keys_jump", "Jump").c_str(),
                "jump_action", GAME_ACTION_JUMP);
    ImGui::Separator();

    if (m_bPressingKey) {
      eVKKeyCode result = eKeyboardMan::GetLastKey();

      if (result >= VK_BACKSPACE && result < VK_KEY_NONE) {
        *m_pCurrentVarToChange = result;
        m_bPressingKey = false;
      }
    }
    break;
  case MOUSE:
    ImGui::TextWrapped(
        GetLang()
            .ReadString("MenuMain", "stn_menu_text",
                        "All user settings are saved to FableMenu\\user.ini.")
            .c_str());
    ImGui::Text(GetLang()
                    .ReadString("Mouse", "mouse_sensitivity", "Sensitivity")
                    .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##slider_mouse", &SettingsMgr->mouse.sens, 0, 10.0f);
    ImGui::PopItemWidth();
    ImGui::Checkbox(
        GetLang().ReadString("Mouse", "mouse_invert_x", "Invert X").c_str(),
        &SettingsMgr->mouse.invert_x);
    ImGui::Checkbox(
        GetLang().ReadString("Mouse", "mouse_invert_y", "Invert Y").c_str(),
        &SettingsMgr->mouse.invert_y);
    break;
  default:
    break;
  }

  if (ImGui::Button(
          GetLang().ReadString("Settings", "stn_btn_save", "Save").c_str(),
          {-FLT_MIN, 0})) {
    Notifications->SetNotificationTime(2500);
    Notifications->PushNotification(
        GetLang()
            .ReadString(
                "Settings", "stn_save_notification",
                "Settings saved to FableMenu\\FableMenu.ini and "
                "FableMenu\\user.ini!")
            .c_str());
    GUIImplementationDX9::RequestFontReload();
    SettingsMgr->SaveSettings();
  }

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}

void FableMenu::DrawCreatureList() {
  std::string selectID = "";

  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(GetLang()
                   .ReadString("Creatures", "crt_list_text", "Creatures List")
                   .c_str(),
               &m_bSubmenuActive[SM_Creature_List]);

  static ImGuiTextFilter filter;
  ImGui::TextWrapped(GetLang()
                         .ReadString("Creatures", "crt_list_text_copy",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      GetLang().ReadString("Creatures", "crt_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##wclist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  for (auto &pair : crt_dir) {
    const std::string key = pair.first;
    const std::string value = pair.second.original;
    const std::string display_text =
        pair.second.translate == pair.second.original
            ? pair.second.original
            : pair.second.translate + " [" + pair.second.original + "]";

    if (PassFilterNoCase(filter, display_text.c_str())) {
      bool is_selected = (selectID == key);
      if (ImGui::Selectable(display_text.c_str(), is_selected)) {
        selectID = key;

        char name[256] = {};
        char description[512] = {};
        sprintf(name, "%s", value.c_str());
        sprintf(description, "%s", display_text.c_str());
        CopyToClipboard(name, description);
      }
    }
  }

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}

void FableMenu::DrawObjectList() {
  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(
      GetLang().ReadString("Objects", "obj_list_text", "Object List").c_str(),
      &m_bSubmenuActive[SM_Object_List]);

  static ImGuiTextFilter filter;
  ImGui::TextWrapped(GetLang()
                         .ReadString("Lists", "list_copy_hint",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      GetLang().ReadString("Objects", "obj_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("##wolist");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##olist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  std::string selectID = "";
  for (auto &pair : object_dir) {
    const std::string key = pair.first;
    const std::string value = pair.second.original;
    const std::string display_text =
        pair.second.translate == pair.second.original
            ? pair.second.original
            : pair.second.translate + " [" + pair.second.original + "]";

    if (PassFilterNoCase(filter, display_text.c_str())) {
      bool is_selected = (selectID == key);
      if (ImGui::Selectable(display_text.c_str(), is_selected)) {
        selectID = key;

        char name[256] = {};
        char description[512] = {};
        sprintf(name, "%s", value.c_str());
        sprintf(description, "%s", display_text.c_str());
        CopyToClipboard(name, description);
      }
    }
  }

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}

void FableMenu::DrawParticleList() {
  ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.5f, 0.5f});
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f,
                           ImGui::GetIO().DisplaySize.y / 2.0f},
                          ImGuiCond_Once, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({700, 700}, ImGuiCond_Once);
  ImGui::Begin(GetLang()
                   .ReadString("Particles", "part_list_text", "Particle List")
                   .c_str(),
               &m_bSubmenuActive[SM_Particle_List]);

  static ImGuiTextFilter filter;
  ImGui::TextWrapped(GetLang()
                         .ReadString("Lists", "list_copy_hint",
                                     "Click on any entry to copy to clipboard.")
                         .c_str());
  ImGui::Text(
      GetLang().ReadString("Particles", "part_list_search", "Search").c_str());
  ImGui::PushItemWidth(-FLT_MIN);
  filter.Draw("##wplist");
  ImGui::PopItemWidth();

  ImGui::BeginChild("##plist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);

  static int selectID = 0;
  for (int n = 0; n < IM_ARRAYSIZE(szParticleList); n++) {
    if (filter.PassFilter(szParticleList[n])) {
      bool is_selected = (selectID == n);
      if (ImGui::Selectable(szParticleList[n], is_selected)) {
        selectID = n;

        char name[256] = {};
        sprintf(name, "%s", szParticleList[selectID]);
        CopyToClipboard(name);
      }
    }
  }

  ImGui::EndChild();
  ImGui::PopStyleVar();

  ImGui::End();
}

void FableMenu::DrawKeyBind(const char *name, int *var) {
  ImGui::SameLine();

  static char butName[256] = {};
  sprintf(butName, "%s##key%s", eKeyboardMan::KeyToString(*var), name);
  if (ImGui::Button(butName)) {
    m_bPressingKey = true;
    m_pCurrentVarToChange = var;
  }
}

void FableMenu::GameKeyBind(int *var, const char *bindName, const char *name,
                            EGameAction action) {
  CUserProfileManager *profile = CUserProfileManager::Get();
  CActionInputControl input;
  profile->GetAssignedInputForAction(
      action, !FGlobals::GUsePassiveAggressiveMode, &input);

  if (gameKeyCodes[input.KeyboardKey] != *var) {
    EInputKey key = eKeyboardMan::GetInputFromVKKeyCode(*var);

    if (key) {
      profile->SetAssignedInputKeyboard(action, key,
                                        !FGlobals::GUsePassiveAggressiveMode);
    }
  } else {
    *var = gameKeyCodes[input.KeyboardKey];
  }

  ImGui::LabelText("", bindName);
  DrawKeyBind(name, var);
}

void FableMenu::KeyBind(int *var, const char *bindName, const char *name) {
  ImGui::LabelText("", bindName);
  DrawKeyBind(name, var);
}

static CThing *FindAppearanceThing(CThing *target) {
  for (int type : {1, 3, 5}) {
    const auto things = GetRegionThings(type);
    if (std::find(things.begin(), things.end(), target) != things.end())
      return target;
  }
  CPlayer *plr = CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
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
    CharacterAppearance::Update(nullptr, true, FindAppearanceThing);
    UpdateSheathedItems(nullptr);
    if (givePotionState.load() == 1 || givePotionState.load() == 2)
      givePotionState.store(4);
    return;
  }

  CWorld *wrld = CMainGameComponent::Get()->GetWorld();
  UpdateRememberedToggles(wrld);
  if (wrld) {
    CBulletTimeManager *time = wrld->GetBulletTime();
    if (wrld->isLoadRegion()) {
      for (CThing *thing : FableMenu::m_vAttachedParticles) {
        if (thing->isThingAlive()) {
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
        CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
    CharacterAppearance::Update(plr ? plr->GetCharacterThing() : nullptr,
                                wrld->isLoadRegion() || wrld->isLoadSave(),
                                FindAppearanceThing);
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

      if (GetMenu().m_bCustomCameraPos && GetMenu().ms_bFreeCam &&
          GetMenu().m_nFreeCameraMode == FREE_CAMERA_CUSTOM)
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
    return;
  }

  CWorld *wrld = CMainGameComponent::Get()->GetWorld();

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
}

void FableMenu::TakeActionItem(CThing *creature, char *objectName) {
  int id = CThing::GetThingID(objectName);
  CThing *thing =
      CreateThing(id, creature->GetPosition(), 0, 0, 0, (char *)"thing");
  CTCBase *base = (CTCBase *)GameMalloc(sizeof(CTCBase));
  CTCBase *action = (CTCBase *)GameMalloc(512);

  creature->ClearQueuedActions();
  creature->FinishCurrentAction();

  if (strcmp(objectName, "OBJECT_VILLAGE_TAVERN_JUG") == 0)
    new (action) CCreatureAction_PickUpJugToFill(
        (CCreatureAction_PickUpJugToFill *)action, creature, thing);
  else if (strcmp(objectName, "OBJECT_CRATE_SMALL_EXPLOSIVE_01_USABLE") == 0)
    new (action) CCreatureAction_PickUpGenericBox(
        (CCreatureAction_PickUpGenericBox *)action, creature, thing);
  creature->SetCurrentAction(action);
}

bool InGame() {
  if (CMainGameComponent::Get()) {
    if (CMainGameComponent::Get()->GetWorld())
      return true;
  }
  return false;
}

bool IsWindowFocused() { return GetMenu().m_bIsFocused; }

char *GetUTF8String(wchar_t *name) {
  static char utf8Buff[2048] = {};
  int size = WideCharToMultiByte(CP_UTF8, 0, name, -1, NULL, 0, NULL, NULL);

  if (size > sizeof(utf8Buff))
    size = sizeof(utf8Buff);

  WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8Buff, size, NULL, NULL);
  utf8Buff[sizeof(utf8Buff) - 1] = 0;

  return utf8Buff;
}

void CopyToClipboard(char *name, char *description) {
  const size_t len = strlen(name) + 1;
  HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len);
  memcpy(GlobalLock(hMem), name, len);
  GlobalUnlock(hMem);
  OpenClipboard(NULL);
  EmptyClipboard();
  SetClipboardData(CF_TEXT, hMem);
  CloseClipboard();
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(
      GetLang()
          .ReadString("Lists", "list_notification", "Copied %s to clipboard!")
          .c_str(),
      description);
}

void CopyToClipboard(char *name) {
  const size_t len = strlen(name) + 1;
  HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len);
  memcpy(GlobalLock(hMem), name, len);
  GlobalUnlock(hMem);
  OpenClipboard(NULL);
  EmptyClipboard();
  SetClipboardData(CF_TEXT, hMem);
  CloseClipboard();
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(
      GetLang()
          .ReadString("Lists", "list_notification", "Copied %s to clipboard!")
          .c_str(),
      name);
}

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
