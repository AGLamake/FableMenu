#include "Sections.h"
#include "../Widgets.h"
#include "../FunctionRegistry.h"
#include "../FunctionKeys.h"
#include "../KeyCapture.h"
#include "../NewMenu.h"
#include "../Rows.h"
#include "../Strings.h"
#include "../Theme.h"
#include "../ThemeEditor.h"
#include "../Themes.h"
#include "../../menu/MenuCommon.h"

namespace {

bool changed = false;
KeyCapture capture;

// [MenuMain] key and English name, the presets then the custom one
const char *const colorNames[][2] = {{"stn_color_gold", "Gold"},
                                     {"stn_color_blue", "Blue"},
                                     {"stn_color_green", "Green"},
                                     {"stn_color_purple", "Purple"},
                                     {"stn_color_custom", "Custom"}};
const int customColor = 4;

const std::string &Own(const char *key) { return NewMenuText("NewMenu", key); }

std::string ColorName(int color) {
  return GetLang().ReadString("MenuMain", colorNames[color][0], colorNames[color][1]);
}

void SetColor(int color) {
  SettingsMgr->iMenuColor = color;
  GUIImplementationDX9::ApplyMenuColor();
  SettingsChanged();
}

void SetCustomColor(const float *color) {
  memcpy(SettingsMgr->customMenuColor, color, sizeof(SettingsMgr->customMenuColor));
  SetColor(customColor);
}

// the folders are read again each time the list is opened
std::vector<eLanguageInfo> languages;

std::vector<std::string> LanguageNames() {
  if (languages.empty())
    languages = FindLanguages();
  std::vector<std::string> names;
  for (const eLanguageInfo &language : languages)
    names.push_back(language.name);
  return names;
}

int CurrentLanguage() {
  for (int i = 0; i < (int)languages.size(); i++)
    if (languages[i].code == GetLang().Code())
      return i;
  return -1;
}

void SetLanguage(int index) {
  if (index < 0 || index >= (int)languages.size() || languages[index].code == GetLang().Code())
    return;
  SettingsMgr->language = languages[index].code;
  SettingsMgr->SaveLanguage();
  GetLang().SetLanguage(SettingsMgr->language);
  LoadAllDictionaries();
}

void ReloadLanguage() {
  GetLang().SetLanguage(SettingsMgr->language);
  LoadAllDictionaries();
  languages = FindLanguages();
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(
      "%s", GetLang().ReadString("MenuMain", "stn_reload_language_done", "Translation reloaded").c_str());
}

// the standard one first, then the folders
std::vector<std::string> ThemeNames() {
  std::vector<std::string> names = {NewMenuText("NewMenu", "theme_standard")};
  for (const Themes::Entry &theme : Themes::List())
    names.push_back(theme.name);
  return names;
}

int CurrentTheme() {
  const std::vector<Themes::Entry> &themes = Themes::List();
  for (int i = 0; i < (int)themes.size(); i++)
    if (themes[i].folder == SettingsMgr->sTheme)
      return i + 1;
  return 0;
}

void SetTheme(int index) {
  const std::vector<Themes::Entry> &themes = Themes::List();
  if (index < 0 || index > (int)themes.size())
    return;
  // what is being edited belongs to the old one
  ThemeEditor::Close();
  SettingsMgr->sTheme = index ? themes[index - 1].folder : "";
  SettingsMgr->SaveTheme();
  GUIImplementationDX9::RequestThemeReload();
}

bool OwnAccent() { return Themes::Current().hasColor[ThemeSpec::accent]; }

void Draw(const char *id) {
  if (const MenuFunction *fn = FindFunction(id))
    DrawRow(*fn);
}

// The accent colour as a row of swatches, then the other choices of the look
void Look(const std::string &) {
  ImGui::BeginGroup();
  // a theme with a colour of its own keeps it
  ImGui::BeginDisabled(OwnAccent());
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(NewMenuText("Functions", "mcolor").c_str());
  const float side = ImGui::GetFrameHeight(), gap = ImGui::GetStyle().ItemSpacing.x;
  ImGui::SameLine();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                       (side * (customColor + 1) + gap * customColor));
  const int current = SettingsMgr->iMenuColor;
  for (int i = 0; i < customColor; i++) {
    ImGui::PushID(i);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##color", {side, side}))
      SetColor(i);
    const ImVec2 middle = {at.x + side / 2, at.y + side / 2};
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddCircleFilled(middle, side * 0.36f, ImGui::GetColorU32(PresetColor(i)));
    if (i == current || ImGui::IsItemHovered() || ImGui::IsItemFocused())
      draw->AddCircle(middle, side * 0.48f, ImGui::GetColorU32(i == current ? ImGuiCol_Text : ImGuiCol_Border), 0, 1.5f);
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("%s", ColorName(i).c_str());
    ImGui::PopID();
    ImGui::SameLine();
  }
  float color[3];
  memcpy(color, SettingsMgr->customMenuColor, sizeof(color));
  // picking it here chooses the custom colour too
  if (ImGui::ColorEdit3("##custom", color, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel))
    SetCustomColor(color);
  if (current == customColor)
    ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                        ImGui::GetColorU32(ImGuiCol_Text), ImGui::GetStyle().FrameRounding, 0, 1.5f);
  if (ImGui::IsItemHovered())
    NewMenu::SetHint(ColorName(customColor), "");
  ImGui::EndDisabled();
  ImGui::EndGroup();
  if (ImGui::IsItemHovered())
    NewMenu::SetHint(NewMenuText("Functions", "mcolor"), NewMenuText("Functions", "mcolor_hint"));
  NewMenu::MarkRow("mcolor");

  Draw("mside");
  Draw("panelreset");
  Draw("mopacity");
  Draw("mtheme");
  Draw("themere");
  Draw("themeedit");
}

void Screen(const std::string &) {
  Draw("iwin");
  Draw("inative");
  Draw("iw");
  Draw("ih");
}

void UpdateRate(const std::string &) {
  Draw("ifps");
  if (SettingsMgr->iOverwriteConstantFPS == 15)
    return;
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", Own("fps_usual").c_str());
  ImGui::PopTextWrapPos();
  if (MenuButton(Own("fps_back").c_str())) {
    SettingsMgr->iOverwriteConstantFPS = 15;
    SettingsChanged();
  }
}

void Listen(int *var) {
  // the old window may be waiting too
  GetMenu().m_bPressingKey = false;
  FunctionKeys::Cancel();
  capture.Start(var, ImGui::GetFrameCount());
}

void TakeKey() {
  int *target = capture.Target();
  const eVKKeyCode held = capture.Active() ? eKeyboardMan::GetLastKey() : VK_KEY_NULL;
  const int key = capture.Poll(held, ImGui::GetFrameCount());
  if (!key)
    return;
  if (SettingsMgr->IsHotkeyConflict(key, target)) {
    Notifications->SetNotificationTime(2500);
    Notifications->PushNotification(GetLang().ReadString("Keys", "keys_in_use", "%s is already in use!").c_str(),
                                    eKeyboardMan::KeyToString(key).c_str());
    return;
  }
  *target = key;
  SettingsChanged();
}

// One key: its name, then the field; a hotkey can also be left without a key
void KeyRow(const std::string &name, int *var, bool clearable, const std::string &hint = std::string()) {
  const float font = ImGui::GetFontSize(), side = ImGui::GetFrameHeight();
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const float field = (std::min)(font * 11.0f, width * 0.45f);
  ImGui::PushID(var);
  ImGui::BeginGroup();
  ImGui::AlignTextToFramePadding();
  ImGui::PushTextWrapPos(left + width - field - side - ImGui::GetStyle().ItemSpacing.x * 2);
  ImGui::TextUnformatted(name.c_str());
  ImGui::PopTextWrapPos();
  ImGui::SameLine();
  if (clearable && *var) {
    ImGui::SetCursorPosX(left + width - field - side - ImGui::GetStyle().ItemSpacing.x);
    // the multiplication sign
    if (MenuButton("\xC3\x97", {side, side})) {
      *var = 0;
      capture.Cancel();
      SettingsChanged();
    }
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("%s", GetLang().ReadString("Keys", "keys_clear", "Clear").c_str());
    ImGui::SameLine();
  }
  ImGui::SetCursorPosX(left + width - field);
  const bool waiting = capture.Target() == var;
  const std::string text = waiting ? GetLang().ReadString("Keys", "keys_press_key", "Press a key!")
                           : *var  ? eKeyboardMan::KeyToString(*var)
                                   : GetLang().ReadString("Keys", "keys_not_set", "Not set");
  if (waiting)
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
  // the text may change, the id must not
  if (MenuButton((text + "###key").c_str(), {field, 0.0f}))
    Listen(var);
  if (waiting)
    ImGui::PopStyleColor();
  ImGui::EndGroup();
  if (!hint.empty() && ImGui::IsItemHovered())
    NewMenu::SetHint(name, hint);
  ImGui::PopID();
}

void Caption(const std::string &text) {
  ImGui::Spacing();
  ImGui::TextDisabled("%s", text.c_str());
}

void Heading(const std::string &text) {
  ImGui::Spacing();
  ImGui::PushFont(HeadingFont());
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopFont();
}

void Keys(const std::string &) {
  // before the fields, so the key that is taken does not press one
  TakeKey();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", Own("keys_intro").c_str());
  ImGui::PopTextWrapPos();

  Heading(Own("keys_functions"));
  static const struct {
    eHotkey hotkey;
    const char *id;
  } hotkeys[] = {
      {HK_HERO_GOD_MODE, "god"},      {HK_INFINITE_HEALTH, "inf_hp"},     {HK_INFINITE_WILL, "inf_will"},
      {HK_SLOWMOTION, "slowmo"},      {HK_HERO_JUMP, "jump"},             {HK_HERO_SPRINT, "sprint"},
      {HK_ENEMY_GOD_MODE, "enemygod"}, {HK_KILL_MODE, "killmode"},        {HK_FREE_CAMERA, "freecam"},
      {HK_TELEPORT_TO_CAMERA, "tpcam"}, {HK_TOGGLE_HUD, "hud"},           {HK_QUICK_SAVE, "save"},
  };
  static_assert(IM_ARRAYSIZE(hotkeys) == HK_COUNT, "a row for every hotkey");
  const std::string &help = GetLang().ReadString(
      "Keys", "keys_hotkeys_help",
      "Work while playing, with the menu open or closed. Not assigned by default; a key already used by the "
      "menu, the free camera, jump or another hotkey can't be chosen.");
  for (const auto &row : hotkeys)
    KeyRow(NewMenuText("Functions", row.id), &SettingsMgr->iHotkeys[row.hotkey], true, help);

  Heading(Own("keys_others"));
  Caption(Own("keys_others_note"));
  FunctionKeys::DrawList();

  Heading(Own("keys_menu_camera"));
  const auto key = [](const char *id, const char *english, int *var) {
    KeyRow(GetLang().ReadString("Keys", id, english), var, false);
  };
  key("keys_open_close", "Open/Close Menu", &SettingsMgr->iMenuOpenKey);
  Caption(GetLang().ReadString("Keys", "keys_camera", "Camera"));
  key("keys_forward", "Forward", &SettingsMgr->iFreeCameraKeyForward);
  key("keys_back", "Back", &SettingsMgr->iFreeCameraKeyBack);
  key("keys_left", "Left", &SettingsMgr->iFreeCameraKeyLeft);
  key("keys_right", "Right", &SettingsMgr->iFreeCameraKeyRight);
  key("keys_up", "Up", &SettingsMgr->iFreeCameraKeyUp);
  key("keys_down", "Down", &SettingsMgr->iFreeCameraKeyDown);
  Caption(GetLang().ReadString("Keys", "keys_actions_keys", "Actions Keys"));
  SyncGameKey(&SettingsMgr->iHeroJumpKey, GAME_ACTION_JUMP);
  key("keys_jump", "Jump", &SettingsMgr->iHeroJumpKey);
  if (DeveloperMode())
    KeyRow(GetLang().ReadString("Console", "keys_console", "Lua console"), &SettingsMgr->iConsoleKey, true);

  ImGui::Spacing();
  Draw("keyreset");
}

// get and set of a setting that is just a variable
std::function<bool()> Read(const bool *value) {
  return [value] { return *value; };
}

std::function<void(bool)> Write(bool *value) {
  return [value](bool on) {
    *value = on;
    SettingsChanged();
  };
}

std::function<float()> Read(const int *value) {
  return [value] { return (float)*value; };
}

std::function<void(float)> Write(int *value) {
  return [value](float number) {
    *value = (int)number;
    SettingsChanged();
  };
}

} // namespace

void SettingsChanged() { changed = true; }

void SaveChangedSettings() {
  if (!changed)
    return;
  changed = false;
  SettingsMgr->SaveSettings();
}

bool CapturingKey() { return capture.Active() || FunctionKeys::Capturing(); }
void CancelKeyCapture() {
  capture.Cancel();
  FunctionKeys::Cancel();
}
void ExpireKeyCapture(int frame) { capture.Expire(frame); }

void SyncGameKey(const int *var, EGameAction action) {
  // only when our key changes, the first time the page is open included
  static std::map<const int *, int> written;
  auto last = written.find(var);
  CUserProfileManager *profile = CUserProfileManager::Get();
  if (!profile) {
    static bool logged = false;
    if (!logged)
      LogWarning("No user profile yet, the game's keys stay as they are");
    logged = true;
    return;
  }
  if (last != written.end() && last->second == *var)
    return;
  written[var] = *var;
  CActionInputControl input;
  profile->GetAssignedInputForAction(action, !FGlobals::GUsePassiveAggressiveMode, &input);

  EInputKey key = eKeyboardMan::GetInputFromVKKeyCode(*var);
  const bool known = (unsigned)input.KeyboardKey < IM_ARRAYSIZE(gameKeyCodes);
  if (key && (!known || gameKeyCodes[input.KeyboardKey] != *var))
    profile->SetAssignedInputKeyboard(action, key, !FGlobals::GUsePassiveAggressiveMode);
}

void RegisterSettingsSection() {
  RegisterFunctions({
      FnBlock("~look", 0, Look),
      FnChoice("mtheme", 0, ThemeNames, CurrentTheme, SetTheme),
      FnButton("themere", 0, [] { GUIImplementationDX9::RequestThemeReload(); }),
      FnButton("themeedit", 0, ThemeEditor::Open),
      [] {
        MenuFunction fn = FnChoice("mcolor", 0,
               [] {
                 std::vector<std::string> names;
                 for (int i = 0; i <= customColor; i++)
                   names.push_back(ColorName(i));
                 return names;
               },
               [] { return SettingsMgr->iMenuColor; }, SetColor);
        fn.ready = [] { return !OwnAccent(); };
        return fn;
      }(),
      FnChoice("mside", 0, [] { return std::vector<std::string>{Own("side_left"), Own("side_right")}; },
               // neither while the panel stands away from the sides
               [] { return SettingsMgr->fPanel[0] < 0.0f ? SettingsMgr->iMenuSide : -1; },
               [](int side) {
                 SettingsMgr->iMenuSide = side;
                 SettingsMgr->fPanel[0] = -1.0f;
                 SettingsChanged();
               }),
      FnSlider("mopacity", 0, 60.0f, 100.0f, 1.0f, [] { return SettingsMgr->fMenuOpacity * 100.0f; },
               [](float percent) {
                 SettingsMgr->fMenuOpacity = percent / 100.0f;
                 GUIImplementationDX9::ApplyMenuColor();
                 SettingsChanged();
               }),
      FnButton("panelreset", 0,
               [] {
                 const float standard[4] = {-1.0f, 0.0f, 0.0f, 0.0f};
                 memcpy(SettingsMgr->fPanel, standard, sizeof(standard));
                 SettingsChanged();
               }),
      // says that there is no button to press
      FnBlock("setsave", 0,
              [](const std::string &) { ImGui::TextDisabled("%s", NewMenuText("Functions", "setsave").c_str()); }),
      FnNumber("mscale", 0, eSettingsManager::MIN_MENU_SCALE, eSettingsManager::MAX_MENU_SCALE, 0.1f,
               [] { return SettingsMgr->fMenuScale; },
               [](float scale) {
                 SettingsMgr->fMenuScale = scale;
                 SettingsMgr->SaveMenuScale();
                 GUIImplementationDX9::RequestFontReload();
               }),
      [] {
        MenuFunction fn = FnChoice("mlang", 0, LanguageNames, CurrentLanguage, SetLanguage);
        fn.opened = [] { languages = FindLanguages(); };
        return fn;
      }(),
      FnButton("langre", 0, ReloadLanguage),
      FnToggle("remember", FnPinnable, [] { return SettingsMgr->bRememberToggles; },
               [](bool on) {
                 SettingsMgr->bRememberToggles = on;
                 SettingsMgr->SaveRememberToggles();
                 if (on)
                   RememberCurrentToggles();
               }),
      FnToggle("showcrash", FnPinnable, [] { return SettingsMgr->bShowCrashing; },
               [](bool on) {
                 SettingsMgr->bShowCrashing = on;
                 SettingsMgr->SaveShowCrashing();
               }),
      FnToggle("dev", FnPinnable, [] { return SettingsMgr->bDeveloperMode; },
               [](bool on) {
                 SettingsMgr->bDeveloperMode = on;
                 SettingsMgr->SaveDeveloperMode();
               }),

      FnBlock("~keys", 0, Keys),
      FnButton("askagain", 0, AskEverythingAgain),
      FnButton("keyreset", FnConfirm,
               [] {
                 SettingsMgr->ResetKeys();
                 FunctionKeys::ClearAll();
                 capture.Cancel();
                 SettingsChanged();
               }),

      FnSlider("msens", 0, 0.0f, 10.0f, 0.01f, [] { return SettingsMgr->mouse.sens; },
               [](float sens) {
                 SettingsMgr->mouse.sens = sens;
                 SettingsChanged();
               }),
      FnSlider("psens", 0, 0.05f, 2.0f, 0.01f, [] { return SettingsMgr->mouse.possess_sens; },
               [](float sens) {
                 SettingsMgr->mouse.possess_sens = sens;
                 SettingsChanged();
               }),
      FnToggle("minvx", FnPinnable, Read(&SettingsMgr->mouse.invert_x), Write(&SettingsMgr->mouse.invert_x)),
      FnToggle("minvy", FnPinnable, Read(&SettingsMgr->mouse.invert_y), Write(&SettingsMgr->mouse.invert_y)),
      FnToggle("mabs", FnRestart, Read(&SettingsMgr->bAbsoluteMouse), Write(&SettingsMgr->bAbsoluteMouse)),

      FnBlock("~screen", 0, Screen),
      FnToggle("iwin", FnRestart, Read(&SettingsMgr->bUseBuiltInWindowedMode), Write(&SettingsMgr->bUseBuiltInWindowedMode)),
      FnToggle("inative", FnRestart, Read(&SettingsMgr->bNativeFullscreen), Write(&SettingsMgr->bNativeFullscreen)),
      FnNumber("iw", FnRestart, 1.0f, 16384.0f, 1.0f, Read(&SettingsMgr->iDefaultX), Write(&SettingsMgr->iDefaultX)),
      FnNumber("ih", FnRestart, 1.0f, 16384.0f, 1.0f, Read(&SettingsMgr->iDefaultY), Write(&SettingsMgr->iDefaultY)),
      FnBlock("~fps", 0, UpdateRate),
      FnNumber("ifps", FnRestart, 1.0f, 1000.0f, 1.0f, Read(&SettingsMgr->iOverwriteConstantFPS), Write(&SettingsMgr->iOverwriteConstantFPS)),
      FnToggle("islow", FnRestart | FnPinnable, Read(&SettingsMgr->bSlowMotionEffectsEverything), Write(&SettingsMgr->bSlowMotionEffectsEverything)),
      FnToggle("ilog", 0, Read(&SettingsMgr->bDetailedLog), Write(&SettingsMgr->bDetailedLog)),
  });
}
