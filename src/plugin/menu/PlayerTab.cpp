#include "MenuCommon.h"
#include "HeroParts.h"
#include "SearchList.h"
#include "../../fable/GameAccess.h"

void RespawnHero(const std::string &definition, bool uninit) {
  // the old hero must not be left half removed, so all of it in one action;
  // the queue drops it if the world is loading
  WorldActions::Queue([definition, uninit,
                       rubbishMovement = definition != "CREATURE_HERO_BALVERINE"](CWorld *) {
    CPlayer *plr = Game::MainPlayer();
    if (!plr || !CodePatches::Set(CodePatches::ReinitCharacter, !uninit))
      return;
    if (!FGlobals::GOverridePlayerStartPosFromConsole) {
      FGlobals::GOverridePlayerStartPosFromConsole = 1;
    }

    FGlobals::GUseRubbishMovementMethod = rubbishMovement;

    if (uninit) {
      plr->UninitCharacter();
    }

    CCharString defName((char *)definition.c_str());
    plr->InitCharacterAs(&defName);
    CodePatches::Set(CodePatches::ReinitCharacter, false);
    plr->AddMode(PLAYER_MODE_VIEW_HERO, 0);
    plr->RemoveMode(PLAYER_MODE_VIEW_HERO);
  });
}

void FableMenu::DrawPlayerTab() {
  CPlayer *plr = Game::MainPlayer();
  CThing *t = plr ? plr->GetCharacterThing() : nullptr;
  if (!t)
    return;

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
    // the game's own list, read in place
    std::vector<EPlayerMode> playerModes;
    if (auto *head = plr->m_lPlayerModes.head) {
      auto *node = head->next;
      for (int count = 0; node && node != head && count < 64;
           ++count, node = node->next)
        playerModes.push_back(node->value);
    }
    int removeID = 0;

    ImGui::BeginChild("#mlist", {0, -ImGui::GetFrameHeightWithSpacing() - 200},
                      true);
    for (EPlayerMode mode : playerModes) {
      // the name of a mode the menu knows, the number of any other
      std::string displayText = std::to_string((int)mode);
      if ((unsigned)mode < NUM_PLAYER_MODE_NAMES)
        displayText = findValue(player_modes_dir, szPlayerModeNames[mode]).second.translate;
      ImGui::LabelText("", "%s", displayText.c_str());

      if (playerModes.size() > 1) {
        ImGui::SameLine();
        ImGui::PushID(removeID);
        if (ImGui::Button(
                GetLang()
                    .ReadString("Player", "player_button_remove", "Remove")
                    .c_str())) {
          WorldActions::Queue([mode](CWorld *) {
            if (CPlayer *plr = Game::MainPlayer())
              plr->RemoveMode(mode);
          });
        }
        ImGui::PopID();
        removeID++;
      }
    }
    ImGui::EndChild();
    static int modeID = 0;
    const Translation *mode = getById(player_modes_dir, modeID);

    static SearchList modes;
    SearchPick pick;
    if (SearchCombo(GetLang().ReadString("Player", "player_mode_name", "Mode Name").c_str(),
                    mode ? mode->translate : "",
                    modes.Get([](SearchRows &rows) { AddSearchRows(rows, player_modes_dir); }), modeID, pick))
      modeID = pick.id;

    if (ImGui::Button(
            GetLang()
                .ReadString("Player", "player_button_add_mode", "Add Mode")
                .c_str(),
            {-FLT_MIN, 0})) {
      WorldActions::Queue([mode = (EPlayerMode)modeID](CWorld *) {
        if (CPlayer *plr = Game::MainPlayer())
          plr->AddMode(mode, 0);
      });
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
      WorldActions::Queue([on = aggressiveMode](CWorld *) {
        CPlayer *plr = Game::MainPlayer();
        if (!plr)
          return;
        if (!FGlobals::GUsePassiveAggressiveMode) {
          FGlobals::GUsePassiveAggressiveMode = 1;
        }

        plr->SetAgressiveMode(on);
      });
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Player", "player_aggressive_help",
        "Switches the player's passive/aggressive mode. This may change how the hero interacts with others.").c_str());
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Player", "player_actions", "Actions")
              .c_str())) {
    DrawActionsCollapse(t);
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Player", "player_character", "Character")
              .c_str())) {
    static bool uninitPlayerCharacter = true;
    static bool playerCharacterDefinitionError = false;
    static std::string playerDef = "CREATURE_HERO";

    if (playerCharacterDefinitionError) {
      ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f),
                         "%s", GetLang()
                             .ReadString("Player", "player_invalid_character",
                                         "Invalid character definition")
                             .c_str());
    }

    static const char *playerCharacterDefs[] = {
        "CREATURE_HERO", "CREATURE_HERO_BALVERINE", "CREATURE_HERO_TRAINING",
        "CREATURE_HERO_CHILD"};

    SearchPick pick;
    if (SearchCombo(GetLang().ReadString("Player", "player_character_definition", "Character Definition").c_str(),
                    ListName(crt_dir, playerDef), [](SearchRows &rows) {
                      for (const char *def : playerCharacterDefs)
                        AddSearchRow(rows, 0, ListName(crt_dir, def), def);
                    }, -1, pick, true))
      playerDef = pick.value;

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
            .ReadString("Player", "player_respawn_position", "Respawn Position")
            .c_str(),
        &FGlobals::GOverridePlayerStartPos->X);
    if (ImGui::Button(GetLang()
                          .ReadString("Player", "player_get_position",
                                      "Get Player Position")
                          .c_str())) {
      ReadPosition(t, *FGlobals::GOverridePlayerStartPos);
    }
    PatchGuard guard(CodePatches::ReinitCharacter);
    if (ImGui::Button(
            GetLang()
                .ReadString("Player", "player_button_respawn", "Respawn Hero")
                .c_str(),
            {-FLT_MIN, 0})) {
      const std::string definition = playerDef;

      if (DefIndex(definition.c_str()) <= 0) {
        playerCharacterDefinitionError = true;
        return;
      } else {
        playerCharacterDefinitionError = false;
      }

      RespawnHero(definition, uninitPlayerCharacter);
    }
  }
}
