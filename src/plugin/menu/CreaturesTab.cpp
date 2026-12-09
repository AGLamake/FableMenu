#include "MenuCommon.h"
#include "../../fable/GameAccess.h"
#include "../HeroPreview.h"

bool previewCreatures = false;

void DrawCreaturePreviewToggle() {
  ImGui::Checkbox(GetLang().ReadString("Preview", "show", "Show the model").c_str(), &previewCreatures);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Preview", "show_help",
      "The chosen one stands in front of the hero while this part of the menu is open. It is only a model: it is removed and not saved.").c_str());
}

// the game can't raise NPCs, so spawn the same one where the body lies
static void ReplaceDeadCreature(CThing *body) {
  WorldActions::Queue([body](CWorld *wrld) {
    const auto bodies = GetRegionDeadCreatures(wrld->GetThingSearchTools());
    if (std::find(bodies.begin(), bodies.end(), body) == bodies.end())
      return;
    CDefString defName;
    CallMethod<0x4C7CC0, CThing *, CDefString *>(body, &defName);
    CCharString buffer;
    CDefString::GetString(&buffer, defName.tablePos);
    char *name = buffer.unk ? buffer.GetStringData() : nullptr;
    const int id = name ? GetThingID(name) : 0;
    CVector position = *body->GetPosition();
    CThing *creature = id > 0 ? CreateCreature(id, &position, 0) : nullptr;
    if (creature)
      body->Kill(false);
    else
      LogWarning("Unable to replace a dead creature (id %d)", id);
  });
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
                         &level, 1, respawns.tiers)) {
      const int count = GuardCountForTier(respawns.quantities, respawns.tiers, level - 1);
      WorldActions::Queue([count](CWorld *) {
        if (CTCVillage *nearest = NearestVillage())
          nearest->SetGuardRespawnCount(count);
      });
    }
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
        WorldActions::Queue([i, quantity](CWorld *) {
          if (CTCVillage *nearest = NearestVillage())
            nearest->SetGuardRespawnQuantity(i, quantity);
        });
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

    CPlayer* plr = Game::MainPlayer();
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
      strncpy_s(creatureName, sizeof(creatureName), clip.c_str(), _TRUNCATE);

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

      DrawCreaturePreviewToggle();
      // hidden after a spawn until another creature is chosen
      static int spawnedId = 0;
      if (spawnedId != creatureId)
        spawnedId = 0;
      if (previewCreatures && !spawnedId)
        HeroPreview::Show(getById(crt_dir, creatureId).second.original, true);

      if (ImGui::Button(
              GetLang()
                  .ReadString("Creatures", "creature_spawn", "Spawn Creature")
                  .c_str(),
              {-FLT_MIN, 0})) {
        LogDebug("Spawning creature %d x%d", creatureId, creatureCount);
        spawnedId = creatureId;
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
              if (!enemy) {
                LogWarning("Creature %d takes no faction", creatureId);
                continue;
              }
              CCharString faction(szFactionName);
              enemy->SetFaction(&faction);

              if (playerFollower && playerCharacter) {
                CIntelligentPointer ptr(creature);

                CTCRegionFollower *rf =
                    (CTCRegionFollower *)playerCharacter->GetTC(
                        TCI_REGION_FOLLOWER);
                if (rf)
                  rf->AddFollower(*ptr);

                CTCFollowed *pf =
                    (CTCFollowed *)playerCharacter->GetTC(
                        TCI_FOLLOWED);
                enemy->AddAlly(playerCharacter);
                if (pf)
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
                if (playerCharacter && strcmp(szFactionName, "FACTION_HERO") == 0)
                  enemy->AddAlly(playerCharacter);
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
    const std::vector<CThing *> bodies = GetRegionDeadCreatures(search);
    for (CThing* body : bodies) {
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

    if (ConfirmButton(
            GetLang()
                .ReadString("CreatureFilter", "filter_kill_all", "Kill All")
                .c_str(),
            GetLang()
                .ReadString("Confirm", "confirm_kill",
                            "Killing characters can break quests and your "
                            "savegame. Continue?")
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
          if (std::find(bodies.begin(), bodies.end(), creature) != bodies.end()) {
            ImGui::SameLine();
            ImGui::PushID(i);
            const bool crashes =
                !isPairEmpty(trnslate) && trnslate.second.crash == "1";
            std::string question = GetLang().ReadString(
                "Confirm", "confirm_replace_dead",
                "The body is removed and a new creature of the same "
                "kind appears. Its quests, home and marriage do not "
                "come back. Continue?");
            if (crashes)
              question = GetLang().ReadString("Creatures", "creature_crash_warning",
                                              "This creature is known to cause crashes when spawned!") +
                         "\n" + question;
            if (ConfirmButton(
                    GetLang()
                        .ReadString("CreatureFilter", "filter_replace_dead",
                                    "Replace With Living")
                        .c_str(),
                    question.c_str()))
              ReplaceDeadCreature(creature);
            ImGui::PopID();
          }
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
    CPlayer *villagePlayer = Game::MainPlayer();
    CTCVillage *village =
        villagePlayer ? villagePlayer->GetPNearestTCVillage() : nullptr;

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
      const bool enable = !disableVillager;
      const std::string def = villagerDef;
      WorldActions::Queue([enable, def](CWorld *) {
        CTCVillage *nearest = NearestVillage();
        if (!nearest)
          return;
        CCharString defName(const_cast<char *>(def.c_str()));
        nearest->EnableVillagerDefTypes(enable, &defName);
      });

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
      const bool enable = toggleGuardVillagers;
      WorldActions::Queue([enable](CWorld *) {
        if (CTCVillage *nearest = NearestVillage())
          nearest->EnableGuards(enable);
      });
    }
    if (ImGui::Button(
            GetLang()
                .ReadString("Village", "village_clear_crimes", "Clear Crimes")
                .c_str(),
            {-FLT_MIN, 0})) {
      WorldActions::Queue([](CWorld *) {
        if (CTCVillage *nearest = NearestVillage())
          nearest->ClearCrimes();
      });
    }

    CThing *villageThing = ((CTCBase *)village)->m_pParentThing;
    CWorld *villageWorld = Game::World();
    CGameScriptInterface *script =
        villageWorld ? villageWorld->GetScriptInterface() : nullptr;
    if (villageThing && script) {
      ImGui::Separator();
      static int villageAttitude = VILLAGE_ATTITUDE_NEUTRAL;
      const std::string attitudeNames[] = {
          GetLang().ReadString("Village", "village_attitude_neutral", "Neutral"),
          GetLang().ReadString("Village", "village_attitude_hostile", "Hostile"),
          GetLang().ReadString("Village", "village_attitude_friendly", "Friendly")};
      ImGui::SetNextItemWidth(12 * ImGui::GetFontSize());
      if (ImGui::BeginCombo(GetLang()
                                .ReadString("Village", "village_attitude",
                                            "Village Attitude")
                                .c_str(),
                            attitudeNames[villageAttitude].c_str())) {
        for (int n = 0; n < IM_ARRAYSIZE(attitudeNames); n++) {
          if (ImGui::Selectable(attitudeNames[n].c_str(), villageAttitude == n))
            villageAttitude = n;
        }
        ImGui::EndCombo();
      }
      ImGui::SameLine();
      const std::string villageWarning = GetLang().ReadString(
          "Confirm", "confirm_village",
          "This changes the whole village and stays in your savegame. "
          "Continue?");
      if (ConfirmButton(GetLang()
                            .ReadString("Village", "village_attitude_apply",
                                        "Apply##attitude")
                            .c_str(),
                        villageWarning.c_str())) {
        const auto attitude = (EScriptVillageAttitude)villageAttitude;
        WorldActions::Queue([attitude](CWorld *wrld) {
          CTCVillage *nearest = NearestVillage();
          CThing *thing = nearest ? ((CTCBase *)nearest)->m_pParentThing : nullptr;
          if (thing && wrld->GetScriptInterface())
            wrld->GetScriptInterface()->SetVillageAttitude(thing, attitude);
        });
      }
      ImGui::SameLine();
      ShowHelpMarker(GetLang().ReadString("Village", "village_attitude_help",
          "Sets how the nearest village treats the hero; a hostile village attacks the hero. Repopulate brings villagers back to the region.").c_str());
      if (ConfirmButton(GetLang()
                            .ReadString("Village", "village_repopulate",
                                        "Repopulate Village")
                            .c_str(),
                        villageWarning.c_str(), {-FLT_MIN, 0}))
        WorldActions::Queue([](CWorld *wrld) {
          CTCVillage *nearest = NearestVillage();
          CThing *thing = nearest ? ((CTCBase *)nearest)->m_pParentThing : nullptr;
          if (thing && wrld->GetScriptInterface())
            wrld->GetScriptInterface()->RepopulateVillage(thing);
        });
    }
    if (ImGui::Button(
            GetLang()
                .ReadString("Village", "village_limbo", "Village Limbo")
                .c_str(),
            {-FLT_MIN, 0})) {
      WorldActions::Queue([](CWorld *) {
        if (CTCVillage *nearest = NearestVillage())
          nearest->SetVillageLimbo(1);
      });
    }
    DrawGuardRespawns(village);
  }
}
