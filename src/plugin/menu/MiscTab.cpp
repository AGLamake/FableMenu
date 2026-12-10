#include "MenuCommon.h"
#include "../../fable/GameAccess.h"

void FableMenu::DrawMiscTab() {
  CWorld *wrld = Game::World();
  ImGui::Separator();
  ImGui::Text("%s", GetLang().ReadString("Misc", "misc_game", "Game").c_str());
  ImGui::Separator();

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
  {
    PatchGuard guard(CodePatches::NoCreatureDecay);
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("Misc", "misc_creature_decay", "Dead Creature Decay")
                .c_str(),
            &creatureDecay)) {
      SetCreatureDecay(creatureDecay);
      RememberToggle(RT_CREATURE_DECAY, creatureDecay);
    }
  }
  ImGui::Separator();
  ImGui::Text("%s", GetLang().ReadString("Misc", "misc_display", "Display").c_str());
  ImGui::Separator();

  if (CHUD *hud = GetHud()) {
    if (ImGui::Checkbox(
            GetLang().ReadString("Misc", "misc_display_hud", "Display HUD").c_str(),
            &hud->m_bDisplay))
      RememberToggle(RT_DISPLAY_HUD, hud->m_bDisplay);
  }
  {
    PatchGuard guard(CodePatches::HideAutoSave);
    if (ImGui::Checkbox(GetLang()
                            .ReadString("Misc", "misc_hide_autosave",
                                        "Hide Auto Save Progress")
                            .c_str(),
                        &FGlobals::GDoNotCallStartAutoSaveProgress)) {
      SetHideAutoSave(FGlobals::GDoNotCallStartAutoSaveProgress);
      RememberToggle(RT_HIDE_AUTOSAVE, FGlobals::GDoNotCallStartAutoSaveProgress);
    }
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Misc", "misc_autosave_help",
      "Hides the auto-save progress display; it does not turn off automatic saving.").c_str());

  ImGui::Separator();
  ImGui::Text("%s", GetLang().ReadString("Misc", "misc_console", "Console").c_str());
  ImGui::Separator();
  LimitedFloat(
      GetLang()
          .ReadString("Misc", "misc_trading_mult", "Trading Price Multiplier")
          .c_str(),
      CTCAIScratchPad::TradingPriceMult, 0.0f, 100.0f);

  if (LimitedInt(
          GetLang()
              .ReadString("Misc", "misc_fade_dist", "Primitive Fade Distance")
              .c_str(),
          &NGlobalConsole::PrimitiveFadeDistance, 0, 10000)) {
    NGlobalConsole::ForcePrimitiveFadeDistance =
        (NGlobalConsole::PrimitiveFadeDistance > 0);
  }
  // zero or less leaves the speed to the game, it starts at -1
  LimitedFloat(
      GetLang()
          .ReadString("Misc", "misc_speed_mult", "Override Speed Multiplier")
          .c_str(),
      &NGlobalConsole::ConsoleOverrideMultiplier, -1.0f, 10.0f);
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

  CPlayer *plr = Game::MainPlayer();
  CThing *t = plr ? plr->GetCharacterThing() : nullptr;
  if (wrld && t) {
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
