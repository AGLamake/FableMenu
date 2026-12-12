#include "MenuCommon.h"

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

  if (settingID != KEYS)
    m_bPressingKey = false;

  switch (settingID) {
  case MENU:
    ImGui::TextWrapped(
        "%s", GetLang()
            .ReadString("MenuMain", "stn_menu_text",
                        "All user settings are saved to FableMenu\\user.ini.")
            .c_str());
    ImGui::Text("%s", GetLang()
                    .ReadString("MenuMain", "stn_menu_scale", "Menu Scale")
                    .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::InputFloat("##", &SettingsMgr->fMenuScale);
    // the same lower bound as when the settings are read
    if (!(SettingsMgr->fMenuScale >= SettingsMgr->MIN_MENU_SCALE))
      SettingsMgr->fMenuScale = SettingsMgr->MIN_MENU_SCALE;
    else if (SettingsMgr->fMenuScale > SettingsMgr->MAX_MENU_SCALE)
      SettingsMgr->fMenuScale = SettingsMgr->MAX_MENU_SCALE;
    ImGui::PopItemWidth();

    {
      const std::string colors[] = {
          GetLang().ReadString("MenuMain", "stn_color_gold", "Gold"),
          GetLang().ReadString("MenuMain", "stn_color_blue", "Blue"),
          GetLang().ReadString("MenuMain", "stn_color_green", "Green"),
          GetLang().ReadString("MenuMain", "stn_color_purple", "Purple"),
          GetLang().ReadString("MenuMain", "stn_color_custom", "Custom")};
      ImGui::Text("%s", GetLang().ReadString("MenuMain", "stn_menu_color", "Menu Color").c_str());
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

    ImGui::Text("%s", GetLang()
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

      if (ImGui::Button(GetLang()
                            .ReadString("MenuMain", "stn_reload_language",
                                        "Reload Translation")
                            .c_str())) {
        GetLang().SetLanguage(SettingsMgr->language);
        LoadAllDictionaries();
        languages = FindLanguages();
        Notifications->SetNotificationTime(2500);
        Notifications->PushNotification(
            "%s", GetLang()
                .ReadString("MenuMain", "stn_reload_language_done",
                            "Translation reloaded")
                .c_str());
      }
      ImGui::SameLine();
      ShowHelpMarker(
          GetLang()
              .ReadString("MenuMain", "stn_reload_language_help",
                          "Reads lang.ini, the name lists and the list of "
                          "languages from the disk again.")
              .c_str());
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
    if (ImGui::Checkbox(GetLang()
                            .ReadString("MenuMain", "stn_developer_mode",
                                        "Developer Mode")
                            .c_str(),
                        &SettingsMgr->bDeveloperMode))
      SettingsMgr->SaveDeveloperMode();
    ImGui::SameLine();
    ShowHelpMarker(
        GetLang()
            .ReadString("MenuMain", "stn_developer_mode_help",
                        "Shows debug items: the Player tab, player and "
                        "creature modes, and manual input of internal names. "
                        "They can break saves or crash the game.")
            .c_str());
    break;
  case INI: {
    ImGui::TextWrapped(
        "%s", GetLang()
            .ReadString("INI", "stn_ini_text",
                        "Window, update rate and slow motion settings require a restart. "
                        "The detailed log applies when saved.")
            .c_str());
    ImGui::LabelText(
        "##", "%s", GetLang().ReadString("INI", "stn_ini_core", "Core").c_str());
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
        GetLang().ReadString("INI", "stn_ini_native", "Fullscreen at desktop resolution").c_str(),
        &SettingsMgr->bNativeFullscreen);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("INI", "stn_ini_native_help",
        "Fixes the stretched main menu. The resolution chosen in the game options is ignored. Restart the game.").c_str());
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
          "%s", GetLang()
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
                     "%s", GetLang().ReadString("Keys", "keys_core", "Core").c_str());
    ImGui::Separator();
    KeyBind(&SettingsMgr->iMenuOpenKey,
            GetLang()
                .ReadString("Keys", "keys_open_close", "Open/Close Menu")
                .c_str(),
            "menu");
    ImGui::Separator();
    ImGui::LabelText(
        "##", "%s", GetLang().ReadString("Keys", "keys_camera", "Camera").c_str());
    ImGui::Separator();

    KeyBind(&SettingsMgr->iFreeCameraKeyForward,
            GetLang().ReadString("Keys", "keys_forward", "Forward").c_str(),
            "x_plus");
    KeyBind(&SettingsMgr->iFreeCameraKeyBack,
            GetLang().ReadString("Keys", "keys_back", "Back").c_str(),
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
        "##", "%s", GetLang()
                  .ReadString("Keys", "keys_actions_keys", "Actions Keys")
                  .c_str());
    ImGui::Separator();
    GameKeyBind(&SettingsMgr->iHeroJumpKey,
                GetLang().ReadString("Keys", "keys_jump", "Jump").c_str(),
                "jump_action", GAME_ACTION_JUMP);
    ImGui::Separator();
    ImGui::LabelText(
        "##", "%s", GetLang().ReadString("Keys", "keys_hotkeys", "Hotkeys").c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Keys", "keys_hotkeys_help",
        "Work while playing, with the menu open or closed. Not assigned by default; a key already used by the menu, the free camera, jump or another hotkey can't be chosen.").c_str());
    ImGui::Separator();
    HotkeyBind(&SettingsMgr->iHotkeys[HK_HERO_GOD_MODE],
               GetLang().ReadString("Misc", "misc_hero_god", "Hero God Mode").c_str(),
               "hk_god");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_INFINITE_WILL],
               GetLang().ReadString("Misc", "misc_inf_will", "Infinite Will").c_str(),
               "hk_will");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_SLOWMOTION],
               GetLang().ReadString("Misc", "misc_slowmotion", "Slowmotion").c_str(),
               "hk_slowmo");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_TELEPORT_TO_CAMERA],
               GetLang()
                   .ReadString("Camera", "cam_teleport_player",
                               "Teleport Player To Camera Location")
                   .c_str(),
               "hk_teleport");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_TOGGLE_HUD],
               GetLang().ReadString("Keys", "keys_toggle_hud", "Show/Hide HUD").c_str(),
               "hk_hud");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_QUICK_SAVE],
               GetLang().ReadString("Hotkeys", "hotkey_quick_save", "Save to AutoSave").c_str(),
               "hk_save");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_INFINITE_HEALTH],
               GetLang().ReadString("Misc", "misc_inf_health", "Infinite Health").c_str(),
               "hk_health");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_HERO_JUMP],
               GetLang().ReadString("Misc", "misc_hero_jump", "Enable Hero Jump").c_str(),
               "hk_jump");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_HERO_SPRINT],
               GetLang().ReadString("Misc", "misc_hero_sprint", "Enable Hero Sprint").c_str(),
               "hk_sprint");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_ENEMY_GOD_MODE],
               GetLang().ReadString("World", "world_enemy_god_mode", "Enemy God Mode").c_str(),
               "hk_enemygod");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_KILL_MODE],
               GetLang().ReadString("World", "world_kill_mode", "Kill Mode").c_str(),
               "hk_killmode");
    HotkeyBind(&SettingsMgr->iHotkeys[HK_FREE_CAMERA],
               GetLang().ReadString("Camera", "cam_free_camera", "Free Camera").c_str(),
               "hk_freecam");
    if (DeveloperMode())
      HotkeyBind(&SettingsMgr->iConsoleKey,
                 GetLang().ReadString("Console", "keys_console", "Lua console").c_str(), "hk_console");
    ImGui::Separator();

    if (m_bPressingKey) {
      eVKKeyCode result = eKeyboardMan::GetLastKey();

      if (result >= VK_BACKSPACE && result < VK_KEY_NONE) {
        if (SettingsMgr->IsHotkeyConflict(result, m_pCurrentVarToChange)) {
          Notifications->SetNotificationTime(2500);
          Notifications->PushNotification(
              GetLang()
                  .ReadString("Keys", "keys_in_use", "%s is already in use!")
                  .c_str(),
              eKeyboardMan::KeyToString(result).c_str());
        } else
          *m_pCurrentVarToChange = result;
        m_bPressingKey = false;
      }
    }
    break;
  case MOUSE:
    ImGui::TextWrapped(
        "%s", GetLang()
            .ReadString("MenuMain", "stn_menu_text",
                        "All user settings are saved to FableMenu\\user.ini.")
            .c_str());
    ImGui::Text("%s", GetLang()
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
    ImGui::Checkbox(
        GetLang().ReadString("Mouse", "mouse_absolute", "Absolute mouse").c_str(),
        &SettingsMgr->bAbsoluteMouse);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Mouse", "mouse_absolute_help",
        "For a mouse that reports a screen position instead of movement: remote access, virtual machines, tablets. Without it the mouse runs away in the game and the free camera. Press Save and restart the game.").c_str());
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


void FableMenu::DrawKeyBind(const char *name, int *var) {
  ImGui::SameLine();

  char butName[256];
  snprintf(butName, sizeof(butName), "%s##key%s", eKeyboardMan::KeyToString(*var).c_str(), name);
  if (ImGui::Button(butName)) {
    m_bPressingKey = true;
    m_pCurrentVarToChange = var;
  }
}

void FableMenu::GameKeyBind(int *var, const char *bindName, const char *name,
                            EGameAction action) {
  // only when our key changes, the first time the page is open included
  static std::map<const int *, int> written;
  auto last = written.find(var);
  CUserProfileManager *profile = CUserProfileManager::Get();
  if (!profile) {
    static bool logged = false;
    if (!logged)
      LogWarning("No user profile yet, the game's keys stay as they are");
    logged = true;
  } else if (last == written.end() || last->second != *var) {
    written[var] = *var;
    CActionInputControl input;
    profile->GetAssignedInputForAction(
        action, !FGlobals::GUsePassiveAggressiveMode, &input);

    EInputKey key = eKeyboardMan::GetInputFromVKKeyCode(*var);
    const bool known = (unsigned)input.KeyboardKey < IM_ARRAYSIZE(gameKeyCodes);
    if (key && (!known || gameKeyCodes[input.KeyboardKey] != *var))
      profile->SetAssignedInputKeyboard(action, key,
                                        !FGlobals::GUsePassiveAggressiveMode);
  }

  ImGui::LabelText("", "%s", bindName);
  DrawKeyBind(name, var);
}

void FableMenu::KeyBind(int *var, const char *bindName, const char *name) {
  ImGui::LabelText("", "%s", bindName);
  DrawKeyBind(name, var);
}

void FableMenu::HotkeyBind(int *var, const char *bindName, const char *name) {
  ImGui::LabelText("", "%s", bindName);
  ImGui::SameLine();

  // the translation may be long, the id after it must not be cut off
  const std::string butName =
      (*var ? eKeyboardMan::KeyToString(*var)
            : GetLang().ReadString("Keys", "keys_not_set", "Not set")) +
      "##key" + name;
  if (ImGui::Button(butName.c_str())) {
    m_bPressingKey = true;
    m_pCurrentVarToChange = var;
  }
  if (*var) {
    ImGui::SameLine();
    ImGui::PushID(name);
    if (ImGui::Button(
            GetLang().ReadString("Keys", "keys_clear", "Clear").c_str()))
      *var = 0;
    ImGui::PopID();
  }
}
