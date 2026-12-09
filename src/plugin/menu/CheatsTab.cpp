#include "MenuCommon.h"
#include "../../fable/GameAccess.h"

void FableMenu::DrawCheatsTab() {
  CPlayer *plr = Game::MainPlayer();
  CWorld *wrld = Game::World();

  ImGui::Separator();
  ImGui::Text("%s", GetLang().ReadString("Misc", "misc_hero", "Hero").c_str());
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
  ImGui::Text("%s", GetLang().ReadString("Cheats", "cheats_world", "World").c_str());
  ImGui::Separator();

  if (ImGui::Checkbox(
          GetLang()
              .ReadString("World", "world_enemy_god_mode", "Enemy God Mode")
              .c_str(),
          &NGlobalConsole::EnemyGodMode))
    RememberToggle(RT_ENEMY_GOD_MODE, NGlobalConsole::EnemyGodMode);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("World", "world_enemy_god_help",
      "Makes enemies invulnerable. This can prevent combat or quest objectives from being completed.").c_str());
  if (plr) {
    bool *enemies = plr->KillMode();
    ImGui::BeginDisabled(!enemies);
    bool none = false;
    ImGui::Checkbox(
        GetLang().ReadString("World", "world_kill_mode", "Kill Mode").c_str(),
        enemies ? enemies : &none);
    ImGui::EndDisabled();
  }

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
}
