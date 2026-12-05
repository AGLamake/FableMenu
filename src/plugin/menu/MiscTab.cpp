#include "MenuCommon.h"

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
