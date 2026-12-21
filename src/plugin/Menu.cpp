#include "Menu.h"
#include "../fable/GameAccess.h"
#include "Settings.h"

#include "../helper/eKeyboardMan.h"
#include "../helper/eMouse.h"

#include "../Fable.h"
#include "../utils/GameExe.h"
#include "../utils/MemoryMgr.h"

#include "../gui/gui_impl_dx9.h"
#include "../gui/imgui/imgui.h"
#include "../gui/notifications.h"


#include "FreeCamera.h"

#include <Windows.h>


#include "../fable/Thing.h"
#include "../fable/DeadCreature.h"
#include "GameTime.h"
#include "BodyModels.h"
#include "CharacterAppearance.h"
#include "HeroTattoos.h"
#include "HeroHands.h"
#include "MapMarks.h"
#include "NpcWeapons.h"
#include "script/ConsoleWindow.h"
#include "script/LuaHost.h"
#include "script/LuaMenu.h"
#include "script/ScriptEditor.h"
#include "ui/ThemeEditor.h"
#include "HeroWeapons.h"
#include "HeroAbilities.h"
#include "AbilityTuning.h"
#include "ItemLimits.h"
#include "WeaponDamage.h"
#include "HeroSize.h"
#include "HeroSnapshot.h"
#include "ConfirmRule.h"
#include "ui/MenuState.h"
#include "ui/Strings.h"
#include "ShieldSound.h"
#include "Scars.h"
#include "ExpressionTuning.h"
#include "ShieldThorns.h"
#include "ValueOverlay.h"
#include "WornHide.h"
#include "ClothingLock.h"
#include "Bodyguards.h"
#include "DoorLocks.h"
#include "FirstPerson.h"
#include "HeroProgress.h"
#include "ItemModels.h"
#include "../core.h"
#include "../gui/log.h"
#include "ui/FunctionKeys.h"
#include "menu/CameraParts.h"
#include "menu/MakeParts.h"
#include "menu/MenuCommon.h"
#include "ui/Cards.h"
#include "ChestKeys.h"
#include "NpcNames.h"
#include "WifeDowry.h"
#include "DeathExperience.h"
#include "FishForecast.h"
#include "ui/HandCursor.h"
#include "ui/NewMenu.h"
#include "ui/Strings.h"
#include "ui/sections/Sections.h"
#include "BuildGhost.h"
#include "Placement.h"
#include "Possession.h"
#include "HeroPreview.h"
#include "CodePatches.h"
#include "ThingTransform.h"
#include "WorldActions.h"
#include <algorithm>
#include <atomic>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <new>
#include <unordered_map>
#include <string>

using namespace Memory::VP;

static FableMenu *g_pMenu = nullptr;

FableMenu &GetMenu() {
  if (!g_pMenu) {
    g_pMenu = new FableMenu();
  }
  return *g_pMenu;
}

void CLang::SetLanguage(const std::string &code) {
  m_code = code;
  m_name = "English";
  // pick up edits of lang.ini made while the game runs
  CIniReader::ClearCache();
  // the old strings are never deleted, the game thread may be using them
  LangStrings *strings = new LangStrings();
  if (code != "en") {
    const std::string name = GetLangIniName(code);
    std::ifstream file(GetPluginDir() + name, std::ios::binary);
    if (file)
      strings->Parse(std::string(std::istreambuf_iterator<char>(file), {}));
    else
      LogWarning("%s not found, strings stay in English", name.c_str());
    m_name = strings->Read("Info", "name", code.c_str());
    LogInfo("Interface language %s (%s)", code.c_str(), m_name.c_str());
  }
  m_strings = strings;
}

CLang &GetLang() {
  static CLang *lang = [] {
    CLang *created = new CLang();
    created->SetLanguage(SettingsMgr->language);
    return created;
  }();
  return *lang;
}

const std::string &HotkeyName(int hotkey) {
  switch (hotkey) {
  case HK_HERO_GOD_MODE: return GetLang().ReadString("Misc", "misc_hero_god", "Hero God Mode");
  case HK_INFINITE_WILL: return GetLang().ReadString("Misc", "misc_inf_will", "Infinite Will");
  case HK_SLOWMOTION: return GetLang().ReadString("Misc", "misc_slowmotion", "Slowmotion");
  case HK_TELEPORT_TO_CAMERA:
    return GetLang().ReadString("Camera", "cam_teleport_player", "Teleport Player To Camera Location");
  case HK_TOGGLE_HUD: return GetLang().ReadString("Keys", "keys_toggle_hud", "Show/Hide HUD");
  case HK_QUICK_SAVE: return GetLang().ReadString("Hotkeys", "hotkey_quick_save", "Save to AutoSave");
  case HK_INFINITE_HEALTH: return GetLang().ReadString("Misc", "misc_inf_health", "Infinite Health");
  case HK_HERO_JUMP: return GetLang().ReadString("Misc", "misc_hero_jump", "Enable Hero Jump");
  case HK_HERO_SPRINT: return GetLang().ReadString("Misc", "misc_hero_sprint", "Enable Hero Sprint");
  case HK_ENEMY_GOD_MODE: return GetLang().ReadString("World", "world_enemy_god_mode", "Enemy God Mode");
  case HK_KILL_MODE: return GetLang().ReadString("World", "world_kill_mode", "Kill Mode");
  default: return GetLang().ReadString("Camera", "cam_free_camera", "Free Camera");
  }
}

bool FableMenu::ms_bFreeCam = false;
bool FableMenu::m_bCustomCameraPos = false;
bool FableMenu::ms_bDisableHUD = false;
bool FableMenu::m_bCustomCameraFOV = false;
float FableMenu::m_fCameraFov = 0.0f;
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

std::string FormatText(const char *format, ...) {
  va_list args;
  va_start(args, format);
  va_list again;
  va_copy(again, args);
  const int length = vsnprintf(nullptr, 0, format, args);
  va_end(args);
  std::string text(length > 0 ? length + 1 : 1, '\0');
  if (length > 0)
    vsnprintf(&text[0], text.size(), format, again);
  va_end(again);
  text.pop_back();
  return text;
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

bool AskSkipped(const std::string &id) {
  return MenuState::ParseList(SettingsMgr->sNoAsk).count(ConfirmKind(id)) != 0;
}

void SkipAsking(const std::string &id) {
  std::set<std::string> kinds = MenuState::ParseList(SettingsMgr->sNoAsk);
  kinds.insert(ConfirmKind(id));
  SettingsMgr->sNoAsk = MenuState::JoinList(kinds);
  SettingsMgr->SaveNoAsk();
}

void AskEverythingAgain() {
  SettingsMgr->sNoAsk.clear();
  SettingsMgr->SaveNoAsk();
}

void NeverAskBox(bool &ticked) {
  ImGui::Checkbox(NewMenuText("NewMenu", "confirm_never").c_str(), &ticked);
}

bool ConfirmButton(const char *label, const char *question, const ImVec2 &size, const char *kind) {
  bool confirmed = false;
  static bool never = false;
  const char *key = kind ? kind : label;
  const std::string title =
      GetLang().ReadString("Confirm", "confirm_title", "Are you sure?") +
      "###confirm";

  ImGui::PushID(label);
  if (ImGui::Button(label, size)) {
    if (AskSkipped(key)) {
      confirmed = true;
    } else {
      never = false;
      ImGui::OpenPopup(title.c_str());
    }
  }

  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  if (ImGui::BeginPopupModal(title.c_str(), nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
    ImGui::TextUnformatted(question);
    ImGui::PopTextWrapPos();
    NeverAskBox(never);
    ImGui::Separator();
    if (ImGui::Button(
            GetLang().ReadString("Confirm", "confirm_yes", "Yes").c_str(),
            {8 * ImGui::GetFontSize(), 0})) {
      if (never)
        SkipAsking(key);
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

int DefIndex(const char *name) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  CCharString defName((char *)name);
  const int index = defs ? defs->GetDefGlobalIndexFromName(&defName) : -1;
  if (index > 0)
    return index;
  LogWarning("The game has no definition %s", name);
  return -1;
}

bool HasDefIndex(int index) {
  auto *defs = reinterpret_cast<unsigned char *>(CGameDefinitionManager::GetDefinitionManager());
  if (!defs || index <= 0)
    return false;
  auto **begin = *reinterpret_cast<void ***>(defs + 0xa4);
  auto **end = *reinterpret_cast<void ***>(defs + 0xa8);
  return begin && index < end - begin && begin[index];
}

bool LimitedFloat(const char *label, float *value, float min, float max) {
  float typed = *value;
  return ImGui::InputFloat(label, &typed) && InputLimits::Accept(typed, min, max, *value);
}

bool LimitedInt(const char *label, int *value, int min, int max, int step) {
  int typed = *value;
  if (!ImGui::InputInt(label, &typed, step))
    return false;
  *value = InputLimits::Clamp(typed, min, max);
  return true;
}

bool SetBrain(CThing *creature, const char *name) {
  const int index = DefIndex(name);
  int brain = 0;
  if (index > 0)
    CGameDefinitionManager::GetDefinitionManager()->GetOpinionPersonalitDef(index, &brain);
  if (!brain) {
    LogWarning("Brain %s not set", name);
    return false;
  }
  creature->SetNewBrain(brain);
  return true;
}

void QueueMove(CThing *thing, const CVector &position) {
  WorldActions::QueueOnThing(thing, [position](CWorld *, CThing *thing) {
    if (!ThingTransform::MoveTo(thing, position))
      LogWarning("A thing was not moved, it has no physics or there is no loaded map");
  });
}

bool ReadPosition(CThing *thing, CVector &position) {
  const CVector *pos = thing ? thing->GetPosition() : nullptr;
  if (!pos) {
    LogWarning("Unable to read a position, there is no thing or it has no physics");
    return false;
  }
  position = *pos;
  return true;
}

std::string ToLowerUTF8(const char *text) {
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

bool SearchFilter::Pass(const std::string &lowered) {
  if (lowerOf != input.InputBuf) {
    lowerOf = input.InputBuf;
    strncpy_s(lower.InputBuf, ToLowerUTF8(input.InputBuf).c_str(), _TRUNCATE);
    lower.Build();
  }
  return lower.PassFilter(lowered.c_str());
}


std::vector<CThing*> GetRegionThings(int type)
{
    std::vector<CThing*> result;
    GetRegionThings(type, result);
    return result;
}

void GetRegionThings(int type, std::vector<CThing*> &result)
{
    result.clear();
    CWorld* world = Game::World();
    if (!world) return;

    CThingSearchTools* search = world->GetThingSearchTools();
    if (!search) return;

    FableList* fableList = search->PeekTypeList(type);
    if (fableList)
        result.reserve(fableList->size);

    int skipped = 0, skippedIndex = 0;
    ForEachInList(fableList, 10000, [&](CThing* thing) {
        if (thing->HasDefinition()) {
            result.push_back(thing);
        } else {
            skippedIndex = thing->GetDefIndex();
            skipped++;
        }
        return true;
    });

    // called every frame, so report only a change
    static int lastSkipped = 0;
    if (skipped && skipped != lastSkipped) {
        LogWarning("Region list %d: %d things without a definition (index %d)",
                   type, skipped, skippedIndex);
        lastSkipped = skipped;
    }
}

CThing *RegionThing(CThing *thing, int type) {
  if (!thing)
    return nullptr;
  CWorld *world = Game::World();
  CThingSearchTools *search = world ? world->GetThingSearchTools() : nullptr;
  FableList *list = search ? search->PeekTypeList(type) : nullptr;
  bool found = false;
  // no copy of the region: this runs every frame for the picked thing
  ForEachInList(list, 10000, [&](CThing *other) {
    found = other == thing && other->HasDefinition();
    return !found;
  });
  return found ? thing : nullptr;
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
    GetRegionDeadCreatures(search, result);
    return result;
}

void GetRegionDeadCreatures(CThingSearchTools* search, std::vector<CThing*> &result)
{
    result.clear();
    if (!search) return;
    ForEachInList(search->PeekClassList(), 10000, [&](CThing* thing) {
        if (IsDeadBody(thing))
            result.push_back(thing);
        return true;
    });
}

FableMenu::FableMenu() { strcpy_s(szFactionName, szFactions[0]); }

void FableMenu::OnActivate() { m_bIsActive = !m_bIsActive; }

bool FableMenu::OnBindKey(int key) {
  if (!DeveloperMode() || WaitingForKey() || (m_bIsActive && ImGui::GetIO().WantTextInput))
    return false;
  return LuaHost::OnKey(key, (GetKeyState(VK_CONTROL) & 0x8000) != 0, (GetKeyState(VK_SHIFT) & 0x8000) != 0,
                        (GetKeyState(VK_MENU) & 0x8000) != 0);
}

bool FableMenu::WaitingForKey() const { return m_bPressingKey || CapturingKey(); }

void FableMenu::OnHotkey(int key) {
  if (WaitingForKey())
    return;
  // the console key also closes the console while its input is focused
  if (key == SettingsMgr->iConsoleKey && DeveloperMode()) {
    ConsoleWindow::Toggle(m_bIsActive);
    if (ConsoleWindow::IsOpen())
      m_bIsActive = true;
    return;
  }
  if (m_bIsActive && ImGui::GetIO().WantTextInput)
    return;
  // Ctrl+K is the search of the menu
  if (m_bIsActive && key == 'K' && (GetKeyState(VK_CONTROL) & 0x8000))
    return;
  for (int i = 0; i < HK_COUNT; i++) {
    if (SettingsMgr->iHotkeys[i] == key)
      m_nPendingHotkeys |= 1u << i;
  }
  FunctionKeys::OnKey(key);
}

static void NotifyHotkeyToggle(const std::string &name, bool on) {
  Notifications->SetNotificationTime(1500);
  Notifications->PushNotification(
      "%s: %s", name.c_str(),
      on ? GetLang().ReadString("Hotkeys", "hotkey_on", "On").c_str()
         : GetLang().ReadString("Hotkeys", "hotkey_off", "Off").c_str());
}

void FableMenu::RestoreCameraMode() {
  static bool restored = false;
  if (restored)
    return;
  restored = true;
  if (SettingsMgr->iCameraMode >= 0)
    m_nFreeCameraMode = SettingsMgr->iCameraMode;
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
  if (pending & (1u << HK_FREE_CAMERA)) {
    // flying needs both, and either one keeps the game's camera off
    SetFlying(!(ms_bFreeCam && m_bCustomCameraPos));
    NotifyHotkeyToggle(
        GetLang().ReadString("Camera", "cam_free_camera", "Free Camera"),
        ms_bFreeCam);
  }
  if (pending & (1u << HK_QUICK_SAVE)) {
    const bool queued = !GameFlow::Busy() && GameFlow::CheckSave(wrld) == GameFlow::SaveBlock::None &&
                        GameFlow::Request(GameFlow::Action::Save);
    Notifications->SetNotificationTime(2000);
    Notifications->PushNotification(
        "%s", queued ? GetLang().ReadString("Hotkeys", "hotkey_saving", "Saving to AutoSave").c_str()
                     : GetLang().ReadString("Hotkeys", "hotkey_save_blocked", "The game can't be saved now").c_str());
  }
}

static std::string UnsupportedText() {
  return GetLang().ReadString("Menu", "exe_unsupported",
                              "FableMenu is off: this Fable.exe is not the supported version (Steam).");
}

void FableMenu::ShowStartupHint() {
  if (!GameExe::Supported()) {
    Notifications->SetNotificationTime(8000);
    Notifications->PushNotification("%s", UnsupportedText().c_str());
    return;
  }
  Notifications->SetNotificationTime(5500);
  Notifications->PushNotification(
      GetLang()
          .ReadString("Menu", "menu_running",
                      "FableMenu %s is running! Press %s to open the menu.")
          .c_str(),
      FABLEMENU_VERSION, eKeyboardMan::KeyToString(SettingsMgr->iMenuOpenKey).c_str());
}

void FableMenu::DrawUnsupported() {
  if (!m_bIsActive)
    return;
  ImGui::GetIO().MouseDrawCursor = true;
  bool open = true;
  ImGui::SetNextWindowSize({420, 0}, ImGuiCond_Always);
  ImGui::Begin("FableMenu###unsupported", &open, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextWrapped("%s", UnsupportedText().c_str());
  ImGui::TextDisabled("%s", GameExe::Problem().c_str());
  ImGui::End();
  if (!open)
    m_bIsActive = false;
  HandCursor();
}

void FableMenu::Draw() {
  if (!GameExe::Supported()) {
    DrawUnsupported();
    return;
  }

  // waiting for a key only makes sense while the keys page is on screen
  if (!m_bIsActive || !m_bSubmenuActive[SM_Settings])
    m_bPressingKey = false;
  if (!m_bIsActive) {
    CancelKeyCapture();
    StopSoundPreview();
    SaveChangedSettings();
  }

  // keys and scripts work with the menu closed too, they need the functions and
  // the names of the lists from the start
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    LoadAllDictionaries();
  }
  NewMenu::Register();
  FunctionKeys::Update(m_bIsActive);
  // what the scripts set and run, the same way as a key would
  if (LuaHost::Running()) {
    LuaHost::MenuThread();
    LuaMenu::SetReady();
    LuaMenu::Apply();
  }

  // stays on screen with the menu closed, to walk up to a wall
  DrawNavWalls();

  if (!m_bIsActive) {
    ValueOverlay::Draw();
    StopWorldPick();
    return;
  }

  ImGui::GetIO().MouseDrawCursor = true;

  // one menu at a time
  if (SettingsMgr->bOldMenu) {
    DrawOldWindow();
    if (!ImGui::IsAnyItemActive())
      SaveChangedSettings();
  } else {
    NewMenu::Draw();
    Cards::Draw();
  }

  if (m_bSubmenuActive[SM_Settings])
    DrawSettings();

  DrawWorldPick();

  if (m_bSubmenuActive[SM_Particle_List])
    DrawParticleList();

  if (m_bSubmenuActive[SM_Creature_List])
    DrawCreatureList();

  if (m_bSubmenuActive[SM_Object_List])
    DrawObjectList();

  ConsoleWindow::Draw();
  ScriptEditor::Draw();
  ThemeEditor::Draw();
  HandCursor();
}

void FableMenu::SetOldMenu(bool old) {
  SettingsMgr->bOldMenu = old;
  SettingsMgr->SaveOldMenu();
  // the windows of one menu do not stay with the other
  for (bool &open : m_bSubmenuActive)
    open = false;
  m_bPressingKey = false;
  CancelKeyCapture();
}

void FableMenu::DrawOldWindow() {
  bool open = true;
  ImGui::Begin(GetLang()
                   .ReadString("Window", "main_window", "FableMenu by ermaccer")
                   .c_str(),
               &open, ImGuiWindowFlags_MenuBar);
  if (!open)
    m_bIsActive = false;
  {
    ImGui::SetWindowSize({600, 500}, ImGuiCond_Once);
    if (ImGui::BeginMenuBar()) {
      if (ImGui::MenuItem(NewMenuText("NewMenu", "new_menu").c_str()))
        SetOldMenu(false);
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
      if (DeveloperMode() &&
          ImGui::MenuItem(GetLang().ReadString("Console", "con_menu", "Console").c_str(), nullptr,
                          ConsoleWindow::IsOpen()))
        ConsoleWindow::SetOpen(!ConsoleWindow::IsOpen());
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
}

void FableMenu::Process() {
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
    if (RegionThing(target, type))
      return target;
  }
  // weapons the hero or a creature carries
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return nullptr;
  std::vector<CThing *> holders = GetRegionThings(1);
  if (CThing *hero = Game::Hero())
    holders.push_back(hero);
  for (const char *slot : {"CARRY_SLOT_PRIMARY_SHEATHE", "CARRY_SLOT_SECONDARY_SHEATHE",
                           "CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND",
                           "CARRY_SLOT_BOTH_HANDS"}) {
    CCharString name((char *)slot);
    const int index = defs->GetDefGlobalIndexFromName(&name);
    if (index < 0)
      continue;
    for (CThing *holder : holders) {
      CTCCarrying *carrying = (CTCCarrying *)holder->GetTC(TCI_CARRYING);
      if (carrying && carrying->GetThingInCarrySlot(index) == target)
        return target;
    }
  }
  return nullptr;
}

// The class name of the object at the address, read from its run-time type info, or null
static const char *ObjectClass(const void *object) {
  __try {
    const uintptr_t address = reinterpret_cast<uintptr_t>(object);
    if (address < 0x10000 || address > 0x7FFF0000 || (address & 3))
      return nullptr;
    const uintptr_t vtable = *reinterpret_cast<const uintptr_t *>(address);
    if (vtable < 0x400000 || vtable > 0x7FFF0000)
      return nullptr;
    const uintptr_t locator = *reinterpret_cast<const uintptr_t *>(vtable - 4);
    if (locator < 0x400000 || locator > 0x7FFF0000 || *reinterpret_cast<const uint32_t *>(locator) != 0)
      return nullptr;
    const uintptr_t type = *reinterpret_cast<const uintptr_t *>(locator + 12);
    if (type < 0x400000 || type > 0x7FFF0000)
      return nullptr;
    const char *name = reinterpret_cast<const char *>(type + 8);
    return name[0] == '.' && name[1] == '?' ? name : nullptr;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

static bool ReadWord(const void *address, uintptr_t &value) {
  __try {
    value = *reinterpret_cast<const uintptr_t *>(address);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

// What a creature holds: the objects its fields point to, by class name
static std::string HeldObjects(const CThing *creature) {
  std::string result;
  for (int offset = 0x60; offset < 0x280; offset += 4) {
    uintptr_t value = 0;
    if (!ReadWord(reinterpret_cast<const unsigned char *>(creature) + offset, value))
      break;
    if (const char *name = ObjectClass(reinterpret_cast<const void *>(value))) {
      char item[96];
      snprintf(item, sizeof(item), " +%X %.60s;", offset, name + 4);
      result += item;
    }
  }
  return result;
}

// CThingCreatureBase::OnHit: what a hit does to a creature that ends up with no health
using OnHitFn = void(__fastcall *)(CThing *, int, unsigned char *);
static OnHitFn originalOnHit = nullptr;

static void __fastcall WatchOnHit(CThing *creature, int edx, unsigned char *hit) {
  const float before = creature->m_fHealth;
  const auto *pre = reinterpret_cast<const unsigned char *>(creature);
  const unsigned preFlags = *reinterpret_cast<const unsigned *>(pre + 0x38);
  const unsigned preType = pre[0xBC], preState = pre[0x91];
  const bool accepts = reinterpret_cast<bool(__fastcall *)(unsigned char *, int, CThing *)>(0x8685A0)(hit, 0, creature);
  originalOnHit(creature, edx, hit);
  const float after = creature->m_fHealth;
  if (creature != Game::Hero())
    LogInfo("Hit %p: health %.2f -> %.2f, before 38 %08X 91 %02X, after 38 %08X 91 %02X", (void *)creature, before,
            after, preFlags, preState, *reinterpret_cast<const unsigned *>(pre + 0x38), pre[0x91]);
  if (creature != Game::Hero() && before >= 0.0001f && after < 0.0001f)
    LogInfo("Fatal hit before: 38 %08X BC %02X 91 %02X, accepts %d", preFlags, preType, preState, accepts);
  if (creature != Game::Hero() && after < 0.0001f && (before >= 0.0001f || !IsDeadOrBody(creature))) {
    char params[80] = {};
    for (int i = 0; i < 20; ++i)
      snprintf(params + i * 3, 4, "%02X ", hit[0x14 + i]);
    const auto *bytes = reinterpret_cast<const unsigned char *>(creature);
    LogInfo("OnHit: thing %p health %.2f -> %.2f, hit 14..27 %s, creature 24 %08X 30 %08X 38 %08X 91 %02X 92 %02X",
            (void *)creature, before, after, params, *reinterpret_cast<const unsigned *>(bytes + 0x24),
            *reinterpret_cast<const unsigned *>(bytes + 0x30), *reinterpret_cast<const unsigned *>(bytes + 0x38),
            bytes[0x91], bytes[0x92]);
  }
}

static void WatchHits() {
  static bool tried = false;
  if (tried)
    return;
  tried = true;
  if (!Memory::MemEquals(0x667D30, {0x83, 0xec, 0x18, 0x53, 0x57, 0xc7, 0x44, 0x24, 0x1c}))
    return;
  if (MH_CreateHook(reinterpret_cast<void *>(0x667D30), reinterpret_cast<void *>(&WatchOnHit),
                    reinterpret_cast<void **>(&originalOnHit)) == MH_OK)
    MH_EnableHook(reinterpret_cast<void *>(0x667D30));
}

// A creature can be left half dead: no health, the flags of dying set, but the death never
// finishes, so it stands up alive. Finish it once it has been like that for a while.
static void FinishStuckDeaths(CWorld *wrld) {
  static std::map<CThing *, DWORD> since;
  static DWORD checked = 0;
  const DWORD now = GetTickCount();
  if (!wrld || wrld->isLoadRegion() || wrld->isLoadSave() || now - checked < 500)
    return;
  checked = now;
  CThing *hero = Game::Hero();
  std::map<CThing *, DWORD> seen;
  for (CThing *creature : GetRegionThings(1)) {
    if (creature == hero || !creature->isThingAlive() || IsDeadOrBody(creature) || creature->m_fHealth > 0.0f ||
        !creature->CanBeKilled())
      continue;
    const auto old = since.find(creature);
    const DWORD first = old != since.end() ? old->second : now;
    if (old != since.end() && now - first >= 1500) {
      const auto *bytes = reinterpret_cast<const unsigned char *>(creature);
      char before[64] = {}, after[64] = {};
      for (int i = 0; i < 12; ++i)
        snprintf(before + i * 3, 4, "%02X ", bytes[0x88 + i]);
      CDefString defName = creature->GetDefName();
      CCharString text;
      CDefString::GetString(&text, defName.tablePos);
      const std::string name = text.GetStringData() ? text.GetStringData() : "?";
      LogInfo("Stuck creature holds:%s", HeldObjects(creature).c_str());
      {
        // the flags the finishing of an action looks at, and the action itself
        uintptr_t flags = 0, action = 0;
        ReadWord(bytes + 0x3C, flags);
        ReadWord(bytes + 0x24, action);
        LogInfo("Flags 3C %08X 24 %08X", (unsigned)flags, (unsigned)action);
        LogInfo("Stuck one: 38 %08X BC %02X 91 %02X", *reinterpret_cast<const unsigned *>(bytes + 0x38), bytes[0xBC],
                bytes[0x91]);
        uintptr_t pointer = 0;
        ReadWord(bytes + 0x100, pointer);
        std::string dump;
        for (int offset = 0; offset < 0x70; offset += 4) {
          uintptr_t word = 0;
          if (!ReadWord(reinterpret_cast<const unsigned char *>(pointer) + offset, word))
            break;
          char item[16];
          snprintf(item, sizeof(item), "%08X ", (unsigned)word);
          dump += item;
        }
        LogInfo("Action at %08X: %s", (unsigned)pointer, dump.c_str());
      }
      for (CThing *other : GetRegionThings(1)) {
        if (other != creature && other != hero && other->isThingAlive() && other->m_fHealth > 0.0f &&
            !IsDeadOrBody(other)) {
          LogInfo("A healthy one holds:%s", HeldObjects(other).c_str());
          const auto *ob = reinterpret_cast<const unsigned char *>(other);
          LogInfo("A healthy one: 38 %08X BC %02X 91 %02X", *reinterpret_cast<const unsigned *>(ob + 0x38), ob[0xBC],
                  ob[0x91]);
          break;
        }
      }
      creature->Kill(true);
      for (int i = 0; i < 12; ++i)
        snprintf(after + i * 3, 4, "%02X ", bytes[0x88 + i]);
      LogInfo("Finishing a death that got stuck: %s, thing %p, bytes 88..93 %s-> %s", name.c_str(), (void *)creature,
              before, after);
      continue;
    }
    seen[creature] = first;
  }
  since.swap(seen);
}

void HookWorldUpdate() {
  ShieldSound::Install();
  ShieldThorns::Update();
  Scars::Update();
  UpdateDropPatch();
  UpdateNavWalls();
  if (!InGame()) {
    UpdateRememberedToggles(nullptr);
    Travel::Update(nullptr);
    HeroSnapshot::Update(nullptr);
    ValueOverlay::Update(nullptr);
    GameFlow::Update(nullptr, false);
    LuaHost::Update(nullptr);
    WorldActions::Update(nullptr, true);
    CharacterAppearance::Update(nullptr, true, FindAppearanceThing);
    HeroTattoos::Update(nullptr, true, false);
    WornHide::Update(nullptr, true);
    ClothingLock::Update(nullptr, true);
    HeroHands::Update(nullptr);
    MapMarks::Update(nullptr);
    Cards::Forget();
    FishForecast::Update(nullptr);
    NpcWeapons::Update(nullptr);
    HeroWeapons::Update(nullptr);
    HeroAbilities::Update(nullptr, true, false);
    HeroProgress::Update(nullptr, nullptr, true);
    BuildGhost::Forget();
    Placement::Update(nullptr);
    Possession::Update(nullptr);
    HeroPreview::Update(nullptr, false);
    UpdateSheathedItems(nullptr);
    StopGivingItems();
    return;
  }

  CWorld *wrld = Game::World();
  WatchHits();
  FinishStuckDeaths(wrld);
  UpdateRememberedToggles(wrld);
  Travel::Update(wrld);
  HeroSnapshot::Update(wrld);
  ValueOverlay::Update(wrld);
  GameFlow::Update(wrld, GetMenu().m_bIsActive);
  LuaHost::Update(wrld);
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
                        wrld->isLoadRegion() || wrld->isLoadSave(), GetMenu().m_bIsActive);
    HeroHands::Update(wrld);
    ChestKeys::Install();
    NpcNames::Install();
    NpcNames::Update();
    WifeDowry::Install();
    FishForecast::Update(wrld);
    MapMarks::Update(wrld);
    if (wrld->isLoadSave())
      Cards::Forget();
    DeathExperience::Update(wrld);
    RestoreEffectSwaps();
    ItemLimits::Install();
    WeaponDamage::Install();
    DeathExperience::Start();
    AbilityTuning::Update(wrld->isLoadRegion() || wrld->isLoadSave());
    ExpressionTuning::Update(wrld->isLoadRegion() || wrld->isLoadSave());
    NpcWeapons::Update(wrld);
    HeroWeapons::Update(wrld);
    Bodyguards::Update(wrld);
    DoorLocks::Update(wrld);
    FirstPerson::Update(wrld);
    HeroSize::Update(plr ? plr->GetCharacterThing() : nullptr,
                     wrld->isLoadRegion() || wrld->isLoadSave());
    WornHide::Update(plr ? plr->GetCharacterThing() : nullptr,
                     wrld->isLoadRegion() || wrld->isLoadSave());
    ClothingLock::Update(plr ? plr->GetCharacterThing() : nullptr,
                         wrld->isLoadRegion() || wrld->isLoadSave());
    HeroAbilities::Update(plr ? plr->GetCharacterThing() : nullptr,
                          wrld->isLoadRegion() || wrld->isLoadSave(), GetMenu().m_bIsActive);
    HeroProgress::Update(plr ? plr->GetCharacterThing() : nullptr, wrld->GetScriptInterface(),
                         wrld->isLoadRegion() || wrld->isLoadSave());
    UpdateGivingItems(wrld, plr ? plr->GetCharacterThing() : nullptr);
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
    // after the menu has had its say about the hero's controls
    Possession::Update(wrld);
  } else {
    UpdateSheathedItems(nullptr);
    StopGivingItems();
  }
}

void HookRegularUpdate() {
  eMouse::UpdateMouse();
  GetMenu().Process();

  LuaHost::CheckLoad(Game::World());

  if (!InGame()) {
    GetMenu().ProcessHotkeys(nullptr);
    return;
  }

  CWorld *wrld = Game::World();

  if (wrld) {
    if (wrld->isLoadSave()) {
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
