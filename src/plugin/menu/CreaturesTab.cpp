#include "MenuCommon.h"
#include "SearchList.h"
#include "DefNames.h"
#include "ThingCards.h"
#include "MakeParts.h"
#include "NearParts.h"
#include "VillageParts.h"
#include "../../fable/GameAccess.h"
#include "../HeroPreview.h"
#include "../Bodyguards.h"
#include "../GuardRespawn.h"

bool previewCreatures = false;

void DrawCreaturePreviewToggle() {
  ImGui::Checkbox(GetLang().ReadString("Preview", "show", "Show the model").c_str(), &previewCreatures);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Preview", "show_help",
      "The chosen one stands in front of the hero while this part of the menu is open. It is only a model: it is removed and not saved.").c_str());
}

// the game can't raise NPCs, so spawn the same one where the body lies
void ReplaceDeadCreature(CThing *body) {
  WorldActions::QueueOnThing(body, [](CWorld *wrld, CThing *body) {
    const auto bodies = GetRegionDeadCreatures(wrld->GetThingSearchTools());
    if (std::find(bodies.begin(), bodies.end(), body) == bodies.end())
      return;
    CDefString defName;
    CallMethod<0x4C7CC0, CThing *, CDefString *>(body, &defName);
    CCharString buffer;
    CDefString::GetString(&buffer, defName.tablePos);
    char *name = buffer.unk ? buffer.GetStringData() : nullptr;
    const int id = name ? GetThingID(name) : 0;
    CVector position;
    CThing *creature = id > 0 && ReadPosition(body, position) ? CreateCreature(id, &position, 0) : nullptr;
    if (creature)
      body->Kill(false);
    else
      LogWarning("Unable to replace a dead creature (id %d)", id);
  });
}

// Spawned villagers come without flags for dying; the rest keep their own
void MakeKillable(CWorld *world, CThing *creature) {
  CGameScriptInterface *script = world->GetScriptInterface();
  if (script && !creature->CanBeKilled())
    script->EntitySetAsKillable(creature, true);
}

// The faction, and the hero's company for a follower
void SetUpSpawned(CThing *creature, CThing *hero, const SpawnRequest &request) {
  const bool hadEnemy = creature->HasTC(TCI_ENEMY);
  if (!hadEnemy) {
    CCharString enemyTC((char *)"CTCEnemy");
    creature->AddTC(&enemyTC, 0, 0);
  }
  CTCEnemy *enemy = (CTCEnemy *)creature->GetTC(TCI_ENEMY);
  if (!enemy) {
    LogWarning("Creature %d takes no faction", request.id);
    return;
  }
  // without a choice a creature that came with no faction joins the villagers
  std::string name = request.faction;
  if (name.empty() && !hadEnemy)
    name = "FACTION_VILLAGERS";
  if (!name.empty()) {
    CCharString faction((char *)name.c_str());
    enemy->SetFaction(&faction);
  }

  if (!request.follower) {
    if (request.faction == "FACTION_HERO")
      enemy->AddAlly(hero);
    return;
  }

  Bodyguards::Add(creature);
}

void QueueSpawn(const SpawnRequest &request) {
  if (!ThingTransform::Valid(request.position)) {
    LogWarning("Creature %d is not spawned, the position is wrong", request.id);
    return;
  }
  WorldActions::Queue([request](CWorld *world) {
    CThing *hero = Game::Hero();
    CVector position = request.position;
    for (int i = 1; i <= request.count; i++) {
      CThing *creature = CreateCreature(request.id, &position, 0);
      if (!creature)
        continue;
      MakeKillable(world, creature);
      if (hero)
        SetUpSpawned(creature, hero, request);
      {
        const auto *b = reinterpret_cast<const unsigned char *>(creature);
        LogInfo("Spawned %p: 38 %08X 91 %02X BC %02X", (void *)creature, *reinterpret_cast<const unsigned *>(b + 0x38),
                b[0x91], b[0xBC]);
      }
    }
  });
}

// the guard types of the village, level by level, with how many of each come
void DrawGuardTiers(const CGuardRespawns &respawns) {
  static int nameTypes[8] = {};
  static std::string names[8];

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
          CTCVillage *nearest = NearestVillage();
          if (!nearest)
            return;
          // the level the village is on shouldn't slip when a limit moves
          CGuardRespawns now;
          const bool known = nearest->GetGuardRespawns(&now);
          const int count = nearest->GetGuardRespawnCount();
          if (nearest->SetGuardRespawnQuantity(i, quantity) && known)
            nearest->SetGuardRespawnCount(GuardCountAfterChange(now.quantities, now.tiers, count, i, quantity));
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
}

static void DrawGuardRespawns(CTCVillage *village) {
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

  DrawGuardTiers(respawns);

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

bool PassesFilter(CThing *creature, int filter) {
  switch (filter) {
  case 0: return creature->GetCreatureType() == NOT_HUMAN;
  case 1: return creature->GetCreatureType() == HUMAN_CHILD;
  case 2: return creature->GetCreatureType() == HUMAN_ADULT;
  case 3: return creature->GetCreatureType() == HUMAN_ELDERLY;
  case 4: return creature->HasTC(TCI_BANDIT);
  case 5: return creature->HasTC(TCI_GUARD);
  case 6: return creature->HasTC(TCI_SHOP_KEEPER);
  case 7: return creature->HasTC(TCI_HERO);
  }
  return false;
}

void FableMenu::DrawCreaturesTab()
{
    if (!Game::World()) return;

    CThing* playerCharacter = Game::Hero();

  static CVector creaturePosition = {};
  static int creatureId;
  static int creatureCount = 1;
  static bool advanced;
  static bool playerFollower;

  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Creatures", "creature_text", "Creature Spawner")
              .c_str())) {
    ImGui::TextWrapped("%s", GetLang()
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
      ReadPosition(playerCharacter, creaturePosition);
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
          "%s", GetLang()
              .ReadString("Creatures", "creature_faction", "Faction")
              .c_str());
      ImGui::PushItemWidth(-FLT_MIN);

      static SearchList factions;
      SearchPick faction;
      if (SearchCombo("##faclist", ListName(factions_dir, szFactionName),
                      factions.Get([](SearchRows &rows) { AddSearchRows(rows, factions_dir); }),
                      -1, faction))
        strcpy_s(szFactionName, sizeof(szFactionName), faction.value.c_str());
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
    ImGui::Text("%s", GetLang()
                    .ReadString("Creatures", "creature_name", "Creature Name")
                    .c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang()
                       .ReadString("Creatures", "create_help_list",
                                   "Pick from the list: typing searches it. An internal name or an ID can be typed too.")
                       .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    static SearchList creatures;
    const Translation *named = getById(crt_dir, creatureId);
    SearchPick pick;
    if (SearchCombo("##creature", named ? named->translate : creatureId > 0 ? std::to_string(creatureId) : "",
                    creatures.Get([](SearchRows &rows) { AddSearchRows(rows, crt_dir); }), creatureId, pick, true))
      creatureId = pick.typed ? TypedDef(pick.value) : DefIndex(pick.value.c_str());
    ImGui::PopItemWidth();

    ImGui::InputInt(
        GetLang().ReadString("Creatures", "creature_id", "Creature ID").c_str(),
        &creatureId);
    if (!HasDefIndex(creatureId))
      ImGui::TextWrapped("%s", GetLang()
                             .ReadString("Creatures", "creature_invalid_id",
                                         "Invalid creature ID!")
                             .c_str());
    else {
      LimitedInt(
          GetLang().ReadString("Creatures", "creature_count", "Count").c_str(),
          &creatureCount, 1, InputLimits::maxSpawned);

      const Translation *creature = getById(crt_dir, creatureId);
      const bool crashes = creature && creature->crash == "1";
      if (crashes) {
        ImGui::TextColored(
            ImVec4(1.f, 0.3f, 0.3f, 1.f),
            "%s", GetLang()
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
        HeroPreview::Show(creature ? creature->original : std::string(), true);

      const char *spawn = GetLang().ReadString("Creatures", "creature_spawn", "Spawn Creature").c_str();
      if (crashes ? ConfirmButton(spawn,
                                  GetLang().ReadString("Creatures", "creature_crash_warning",
                                                       "This creature is known to cause crashes when spawned!").c_str(),
                                  {-FLT_MIN, 0}, "crash")
                  : ImGui::Button(spawn, {-FLT_MIN, 0})) {
        LogDebug("Spawning creature %d x%d", creatureId, creatureCount);
        spawnedId = creatureId;
        if (crashes)
          LogWarning("Creature %d is marked as crashing the game", creatureId);
        QueueSpawn({creatureId, creatureCount, creaturePosition, advanced, advanced && playerFollower,
                    advanced ? szFactionName : ""});
      }
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Creatures", "creature_region", "Region Creatures")
              .c_str())) {
    // Read every frame, the game may delete a creature at any moment
    static std::vector<CThing *> regionCreatures;
    static std::vector<CThing *> bodies;
    static std::vector<CThing *> filteredCreatures;
    static ThingCards<CreatureDataWindow> cards;
    static DefNameCache creatureNames;
    static bool displayCreatureFilterOptions;
    static int filteredType = -1;

    GetRegionThings(1, regionCreatures);
    GetRegionDeadCreatures(Game::World()->GetThingSearchTools(), bodies);
    if (!bodies.empty()) {
      static std::vector<CThing *> sorted;
      sorted = regionCreatures;
      std::sort(sorted.begin(), sorted.end());
      for (CThing *body : bodies) {
        if (!std::binary_search(sorted.begin(), sorted.end(), body))
          regionCreatures.push_back(body);
      }
    }
    cards.Keep(regionCreatures);
    const std::vector<CThing *> *creatureList = nullptr;

    size_t creaturesInLocation = regionCreatures.size();
    ImGui::Text(GetLang().ReadString("Creatures", "creature_in_region", "Creatures In Location: %d").c_str(), creaturesInLocation);
    ImGui::Separator();

    if (!displayCreatureFilterOptions || filteredType == -1)
    {
        creatureList = &regionCreatures;
    }
    else
    {
      // Filtered again when the creatures change, and now and then because
      // one can die or turn into a guard without leaving the list
      static std::vector<CThing *> filteredFrom;
      static int filteredBy = -1;
      static int filteredFrame = 0;
      const int frame = ImGui::GetFrameCount();
      if (filteredFrom != regionCreatures || filteredBy != filteredType || frame - filteredFrame >= 30) {
        filteredFrom = regionCreatures;
        filteredBy = filteredType;
        filteredFrame = frame;
        filteredCreatures.clear();
        for (CThing *creature : regionCreatures) {
          if (!IsDeadOrBody(creature) && PassesFilter(creature, filteredType))
            filteredCreatures.push_back(creature);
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
        WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
          if (!IsDeadOrBody(creature))
            creature->Kill(true);
        });
      }
    }
    ImGui::SameLine();
    if (ImGui::Button(GetLang()
                          .ReadString("CreatureFilter", "filter_teleport_all",
                                      "Teleport All")
                          .c_str())) {
      CVector position;
      if (ReadPosition(Game::Hero(), position)) {
        for (auto creature : *creatureList) {
          if (!IsDeadOrBody(creature) && ThingTransform::CanWrite(creature))
            QueueMove(creature, position);
        }
      }
    }

    if (creatureNumber != 0) {
      ImGui::BeginChild("##regionCreatureList",
                        {0, -ImGui::GetFrameHeightWithSpacing() + 400}, true);
      const std::string &openData =
          GetLang().ReadString("CreatureFilter", "filter_open_data", "Open Data");
      const std::string &deadLabel =
          GetLang().ReadString("CreatureFilter", "filter_dead", "Dead");
      ImGuiListClipper clipper;
      clipper.Begin((int)creatureNumber);
      while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
          CThing *creature = (*creatureList)[i];
          const DefName &creatureName = creatureNames.Get(creature, crt_dir, "Unknown");
          const char *thingName = creatureName.display.c_str();

          ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.15f, 0.75f, 0.35f, 1.0f));
          ImGui::PushItemWidth(420.f);
          const bool dead = IsDeadOrBody(creature);
          if (dead)
            ImGui::LabelText("", "%s (%s)", thingName, deadLabel.c_str());
          else
            ImGui::LabelText("", "%s", thingName);
          ImGui::PopStyleColor();
          ImGui::PopItemWidth();

          ImGui::PushID(i);
          if (!dead) {
            ImGui::SameLine();
            if (ImGui::Button(openData.c_str()))
              cards.Toggle(creature, {creature, true});
          } else if (std::find(bodies.begin(), bodies.end(), creature) != bodies.end()) {
            ImGui::SameLine();
            std::string question = GetLang().ReadString(
                "Confirm", "confirm_replace_dead",
                "The body is removed and a new creature of the same "
                "kind appears. Its quests, home and marriage do not "
                "come back. Continue?");
            if (creatureName.crashes)
              question = GetLang().ReadString("Creatures", "creature_crash_warning",
                                              "This creature is known to cause crashes when spawned!") +
                         "\n" + question;
            if (ConfirmButton(
                    GetLang()
                        .ReadString("CreatureFilter", "filter_replace_dead",
                                    "Replace With Living")
                        .c_str(),
                    question.c_str(), ImVec2(0.0f, 0.0f), creatureName.crashes ? "crash" : "replace"))
              ReplaceDeadCreature(creature);
          }
          ImGui::PopID();
        }
      }
      ImGui::EndChild();
    } else {
      ImGui::Separator();
      ImGui::TextColored({1.f, 0.3f, 0.3f, 1.f},
                         "%s", GetLang()
                             .ReadString("CreatureFilter",
                                         "filter_no_creatures",
                                         "No creatures to display")
                             .c_str());
    }

    // a card stays open while the filter hides its creature
    cards.ForEach<CThing>([this](CThing *creature, auto &card) {
      if (IsDeadOrBody(creature))
        return false;
      const std::string title = CardTitle(
          creatureNames.Get(creature, crt_dir, "Unknown").display, "creature", card.number);
      DrawCreatureData(title.c_str(), card.window);
      return card.window.isOpen;
    });
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Village", "village_text", "Village Data")
              .c_str())) {
    CPlayer *villagePlayer = Game::MainPlayer();
    CTCVillage *village =
        villagePlayer ? villagePlayer->GetPNearestTCVillage() : nullptr;

    static std::string villagerDef;
    static bool disableVillager = true;
    static bool toggleGuardVillagers = true;

    if (!village) {
      ImGui::TextColored(
          {1.f, 0.3f, 0.3f, 1.f},
          "%s", GetLang()
              .ReadString("Village", "village_no_village", "No Village")
              .c_str());
      return;
    }

    static SearchList villagers;
    SearchPick villager;
    if (SearchCombo(GetLang().ReadString("Village", "village_villager_def", "Villager Definition").c_str(),
                    ListName(crt_dir, villagerDef),
                    villagers.Get([](SearchRows &rows) { AddSearchRows(rows, crt_dir); }), -1, villager, true))
      villagerDef = villager.value;
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Village", "village_definition_help",
        "Pick a villager definition or type its internal name. Changes affect village members of that definition.").c_str());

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
      const int stance = village->GetStanceToHero();
      if (stance >= 0 && stance < IM_ARRAYSIZE(attitudeNames))
        ImGui::Text("%s: %s", GetLang()
                        .ReadString("Village", "village_attitude_now",
                                    "Attitude now")
                        .c_str(),
                    attitudeNames[stance].c_str());
      if (village->IsHeroWanted())
        ImGui::TextColored({1.f, 0.3f, 0.3f, 1.f}, "%s",
                           GetLang()
                               .ReadString("Village", "village_hero_wanted",
                                           "The hero is wanted here")
                               .c_str());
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
      const std::string &villageWarning = GetLang().ReadString(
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
