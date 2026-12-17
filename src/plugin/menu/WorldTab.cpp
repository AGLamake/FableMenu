#include "MenuCommon.h"
#include "SearchList.h"
#include "WorldParts.h"
#include "MakeParts.h"
#include "../../fable/GameAccess.h"

// the return point reads and sets them on the game thread
static std::atomic<int> weatherModes[3] = {};

int WeatherChosen(int kind) { return weatherModes[kind]; }

void ChooseWeather(int kind, int mode) {
  weatherModes[kind] = mode;
  SetWeatherMode(kind, mode);
}

void TeleportToSite(const std::string &name) {
  WorldActions::Queue([name](CWorld *wrld) {
    CBulletTimeManager *bulletTime = wrld->GetBulletTime();
    if (FableMenu::ms_bSlowmotion && bulletTime) {
      bulletTime->m_bActive = 0;
    }

    CCharString hsp_name((char *)name.c_str());
    wrld->TeleportHeroToHSP(&hsp_name);
  });
}

const char *SaveBlockText(GameFlow::SaveBlock block) {
  static std::string text;
  switch (block) {
  case GameFlow::SaveBlock::Loading:
    text = GetLang().ReadString("World", "save_block_loading", "Wait for the region to load.");
    break;
  case GameFlow::SaveBlock::NoHero:
    text = GetLang().ReadString("World", "save_block_hero", "The hero is not available.");
    break;
  case GameFlow::SaveBlock::Disabled:
    text = GetLang().ReadString("World", "save_block_disabled", "The game does not allow saving right now.");
    break;
  case GameFlow::SaveBlock::Cutscene:
    text = GetLang().ReadString("World", "save_block_cutscene", "Not during a cutscene.");
    break;
  case GameFlow::SaveBlock::Enemies:
    text = GetLang().ReadString("World", "save_block_enemies", "Enemies are nearby.");
    break;
  case GameFlow::SaveBlock::Quest:
    text = GetLang().ReadString("World", "save_block_quest_regions", "Not during a quest. To save anyway, turn off Quest Regions (Region section).");
    break;
  default:
    text.clear();
  }
  return text.c_str();
}

static void DrawSaveAndRest() {
  const bool busy = GameFlow::Busy();
  const GameFlow::SaveBlock block = GameFlow::SaveBlocked();
  if (busy)
    ImGui::BeginDisabled();

  ImGui::BeginDisabled(block != GameFlow::SaveBlock::None);
  if (ImGui::Button(GetLang().ReadString("World", "save_now", "Save to AutoSave").c_str()))
    GameFlow::Request(GameFlow::Action::Save);
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("World", "save_checkpoint", "Checkpoint Here").c_str()))
    GameFlow::Request(GameFlow::Action::CheckPoint);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("World", "save_help",
      "Save to AutoSave writes the game's AutoSave slot; your own save slots are not touched. Checkpoint Here moves the game's checkpoint to this moment: the pause menu saves the world from the last checkpoint. Not available in cutscenes, with enemies nearby or when a quest forbids saving.").c_str());
  if (block != GameFlow::SaveBlock::None)
    ImGui::TextUnformatted(SaveBlockText(block));
  else if (GameFlow::LastSaveResult() == 1)
    ImGui::TextUnformatted(GetLang().ReadString("World", "save_done", "Saved.").c_str());
  else if (GameFlow::LastSaveResult() == 0)
    ImGui::Text("%s %s", GetLang().ReadString("World", "save_failed", "Not saved.").c_str(),
                SaveBlockText(GameFlow::LastSaveBlock()));

  ImGui::Separator();
  if (ConfirmButton(
          GetLang().ReadString("World", "beds_open", "Open All Beds Here").c_str(),
          GetLang().ReadString("World", "beds_open_confirm",
              "Every bed in the loaded area becomes available for sleeping; the change stays in the save. Continue?").c_str()))
    GameFlow::Request(GameFlow::Action::OpenBeds);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("World", "beds_help",
      "Beds the game has marked as unavailable become usable for sleeping. Only beds in the loaded area are changed.").c_str());
  if (GameFlow::OpenedBeds() >= 0)
    ImGui::Text("%s %d / %d",
                GetLang().ReadString("World", "beds_opened", "Opened now / beds:").c_str(),
                GameFlow::OpenedBeds(), GameFlow::TotalBeds());

  if (busy)
    ImGui::EndDisabled();
}

static void DrawPortals() {
  if (!ImGui::TreeNode(GetLang().ReadString("Portals", "title", "Cullis Gates one by one").c_str()))
    return;
  static double nextScan = 0.0;
  if (ImGui::GetTime() >= nextScan) {
    nextScan = ImGui::GetTime() + 1.0;
    WorldActions::Queue([](CWorld *world) { Travel::ScanPortals(world); });
  }
  ShowHelpMarker(GetLang().ReadString("Portals", "help",
      "A ticked gate is active, and stays so in the save. A greyed one was not found in the world. Travelling ahead of the story can break quests.").c_str());
  for (int i = 0; i < Travel::numPortals; ++i) {
    const int state = Travel::PortalState(i);
    bool open = state > 0;
    ImGui::BeginDisabled(state < 0);
    const auto &name = GetLang().ReadString("Portals", Travel::portals[i].key, Travel::portals[i].name);
    if (ImGui::Checkbox((name + "##portal" + std::to_string(i)).c_str(), &open))
      WorldActions::Queue([i, open](CWorld *world) { Travel::SetPortal(world, i, open); });
    ImGui::EndDisabled();
  }
  ImGui::TreePop();
}

static void DrawTravel(CWorld *wrld) {
  const bool busy = Travel::Busy();
  if (busy)
    ImGui::BeginDisabled();

  if (ConfirmButton(
          GetLang().ReadString("World", "travel_open_teleporters", "Open All Cullis Gates").c_str(),
          GetLang().ReadString("World", "travel_open_teleporters_confirm",
              "Every Cullis Gate becomes active and stays so in the save. Travelling ahead of the story can break quests. Continue?").c_str(),
          {-FLT_MIN, 0}))
    Travel::Request(Travel::Action::OpenTeleporters);
  if (Travel::OpenedTeleporters() >= 0)
    ImGui::Text("%s %d / %d",
                GetLang().ReadString("World", "travel_teleporters_opened",
                    "Opened now / active:").c_str(),
                Travel::OpenedTeleporters(), Travel::TotalTeleporters());
  DrawPortals();

  if (ImGui::Button(GetLang().ReadString("World", "travel_gather_followers",
                        "Gather Followers").c_str(), {-FLT_MIN, 0}))
    Travel::Request(Travel::Action::GatherFollowers);
  if (Travel::Followers() >= 0)
    ImGui::Text("%s %d",
                GetLang().ReadString("World", "travel_followers", "Followers:").c_str(),
                Travel::Followers());

  ImGui::Separator();
  ImGui::TextUnformatted(
      GetLang().ReadString("World", "travel_recall", "Guild Seal Return Point").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("World", "travel_recall_help",
      "Where the Guild teleporter sends the hero back after travelling with the Guild Seal. The next use of the seal overwrites it.").c_str());
  if (CGameScriptInterface *script = wrld->GetScriptInterface()) {
    CVector recall;
    script->GetGuildSealRecallPos(&recall);
    if (recall.X == 0.0f && recall.Y == 0.0f && recall.Z == 0.0f)
      ImGui::TextUnformatted(
          GetLang().ReadString("World", "travel_recall_none", "Not set").c_str());
    else
      ImGui::Text("%.1f, %.1f, %.1f", recall.X, recall.Y, recall.Z);
  }
  if (ImGui::Button(GetLang().ReadString("World", "travel_recall_here",
                        "Set To Hero Position").c_str()))
    Travel::Request(Travel::Action::SetRecallHere);
  ImGui::SameLine();
  ImGui::BeginDisabled(!Travel::HasPreviousRecall());
  if (ImGui::Button(GetLang().ReadString("World", "travel_recall_restore",
                        "Restore Previous").c_str()))
    Travel::Request(Travel::Action::RestoreRecall);
  ImGui::EndDisabled();

  ImGui::Separator();
  ImGui::TextUnformatted(
      GetLang().ReadString("World", "travel_marker", "Map Marker").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("World", "travel_marker_help",
      "Marks the hero's position on the minimap. The marker lasts until you remove it or leave the region.").c_str());
  if (ImGui::Button(GetLang().ReadString("World", "travel_marker_place",
                        "Place Here").c_str()))
    Travel::Request(Travel::Action::PlaceMarker);
  ImGui::SameLine();
  ImGui::BeginDisabled(!Travel::HasMarker());
  if (ImGui::Button(GetLang().ReadString("World", "travel_marker_go",
                        "Teleport To Marker").c_str()))
    Travel::Request(Travel::Action::GoToMarker);
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("World", "travel_marker_remove",
                        "Remove").c_str()))
    Travel::Request(Travel::Action::RemoveMarker);
  ImGui::EndDisabled();
  if (Travel::MarkerFailed())
    ImGui::TextUnformatted(GetLang().ReadString("World", "travel_marker_failed",
        "Could not place the marker here.").c_str());

  if (busy)
    ImGui::EndDisabled();
}

// attach: -1 nothing, 0 the camera, 1 the hero
static CThing *CreateParticle(int id, CVector position, int attach) {
  if (FableMenu::ms_bDisableCreateParticle)
    return nullptr;
  CThing *particleThing = CTCDParticleEmitter::Create(id, &position, false);
  if (!particleThing)
    return nullptr;
  FableMenu::m_vCreatedParticles.push_back(
      std::make_unique<CIntelligentPointer>(particleThing));

  CTCDParticleEmitter *particleEmitter =
      (CTCDParticleEmitter *)particleThing->GetTC(TCI_PARTICLE_EMITTER);
  if (!particleEmitter || attach == -1)
    return particleThing;
  if (attach == 0) {
    particleEmitter->AttachToCamera(8, 0.0);
  } else if (CThing *hero = Game::Hero()) {
    CCharString name("body");
    particleEmitter->AttachToThing(hero, 10, &name, 0, 0.0);
  }
  FableMenu::m_vAttachedParticles.push_back(
      std::make_unique<CIntelligentPointer>(particleThing));
  return particleThing;
}

static void ClearParticleAttachments() {
  for (auto &particle : FableMenu::m_vAttachedParticles) {
    CThing *thing = **particle;
    if (!thing || !thing->isThingAlive())
      continue;
    CTCDParticleEmitter *attached =
        (CTCDParticleEmitter *)thing->GetTC(TCI_PARTICLE_EMITTER);
    if (attached)
      attached->ClearAttachments();
  }
  FableMenu::m_vAttachedParticles.clear();
}

static void DestroyParticles() {
  for (auto &particle : FableMenu::m_vCreatedParticles) {
    CThing *thing = **particle;
    if (thing && thing->isThingAlive())
      thing->Kill(false);
  }
  FableMenu::m_vCreatedParticles.clear();
  FableMenu::m_vAttachedParticles.clear();
}

// -1 if the database is not there yet, 0 if the game has no such particle
static int ParticleId(const std::string &name) {
  CCharString ccstrParticle((char *)name.c_str());
  CParticleEmitterDatabase *emitterDatabase = CParticleEmitterDatabase::Get();
  if (!emitterDatabase)
    return -1;
  const int id = emitterDatabase->GetEmitterTemplateHandleFromName(&ccstrParticle);
  return id > 0 ? id : 0;
}

CThing *CreateEffectNow(const std::string &name, const CVector &position, bool &known) {
  const int id = ParticleId(name);
  known = id != 0;
  return id > 0 ? CreateParticle(id, position, -1) : nullptr;
}

bool QueueParticle(const std::string &name, const CVector &position, int attach) {
  const int partId = ParticleId(name);
  if (partId < 0) {
    LogWarning("The particle database is not loaded");
    return true;
  }
  if (partId == 0)
    return false;
  WorldActions::Queue([partId, at = position, attach](CWorld *) {
    CreateParticle(partId, at, attach);
  });
  return true;
}

void QueueClearAttachments() {
  WorldActions::Queue([](CWorld *) { ClearParticleAttachments(); });
}

void QueueDestroyParticles() {
  WorldActions::Queue([](CWorld *) { DestroyParticles(); });
}

void FableMenu::DrawWorldTab() {
  CWorld *wrld = Game::World();
  if (wrld) {
    ImGui::Separator();
    ImGui::Text(
        "%s", GetLang().ReadString("World", "world_settings", "Settings").c_str());
    ImGui::Separator();
    bool *minimap = wrld->GetMinimap();
    if (ImGui::Checkbox(
            GetLang().ReadString("World", "world_minimap", "Minimap").c_str(),
            minimap))
      RememberToggle(RT_MINIMAP, *minimap);
    {
      PatchGuard guard(CodePatches::LandFishing);
      if (ImGui::Checkbox(
              GetLang()
                  .ReadString("World", "world_land_fishing", "Land Fishing")
                  .c_str(),
              &fishingAnywhere)) {
        SetLandFishing(fishingAnywhere);
        RememberToggle(RT_LAND_FISHING, fishingAnywhere);
      }
    }
    bool skipCutscenes = GameFlow::SkipCutscenes();
    if (ImGui::Checkbox(GetLang().ReadString("World", "world_skip_cutscenes",
                            "Skippable Cutscenes").c_str(),
                        &skipCutscenes)) {
      GameFlow::SetSkipCutscenes(skipCutscenes);
      RememberToggle(RT_SKIP_CUTSCENES, skipCutscenes);
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_skip_cutscenes_help",
        "Lets you skip any cutscene with the game's skip button. Some cutscenes were not meant to be skipped; skipping them can break a quest, so save first.").c_str());
    ImGui::Separator();
    if (WeatherControlAvailable() && ImGui::CollapsingHeader(
            GetLang().ReadString("World", "world_weather", "Weather").c_str())) {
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
        if (ImGui::BeginCombo(labels[i].c_str(), choices[WeatherChosen(i)].c_str())) {
          for (int j = 0; j < 3; ++j) {
            if (ImGui::Selectable(choices[j].c_str(), WeatherChosen(i) == j))
              ChooseWeather(i, j);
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
        {
          PatchGuard guard(CodePatches::FreezeTime);
          ImGui::Checkbox(
              GetLang().ReadString("World", "world_set_time", "Freeze time").c_str(),
              &ms_bChangeTime);
        }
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
    static std::string site = szHolySites[0];

    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_quest_regions", "Quest Regions")
                .c_str(),
            &NGlobalConsole::GEnableRegionLockingSaveSystem))
      RememberToggle(RT_QUEST_REGIONS, NGlobalConsole::GEnableRegionLockingSaveSystem);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_quest_regions_help",
        "On in the normal game: during a quest you are warned before leaving its regions, and a save keeps the hero, but the world as it was when the quest began. Turn it off to leave without a warning and to save the world as it is now. Saving from this menu during a quest works only while it is off.").c_str());
    {
      PatchGuard guard(CodePatches::NoRegionBounds);
      if (ImGui::Checkbox(GetLang()
                              .ReadString("World", "world_disable_bounds",
                                          "Disable Region Bounds")
                              .c_str(),
                          &disableRegionBounds)) {
        SetRegionBoundsDisabled(disableRegionBounds);
        RememberToggle(RT_NO_REGION_BOUNDS, disableRegionBounds);
      }
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_bounds_help",
        "Disables region boundary checks. You may reach unfinished or unloaded areas and become stuck.").c_str());
    ImGui::Separator();
    if (m_bForceLoadRegion) {
      ImGui::BeginDisabled();
    }
    ImGui::Text("%s", GetLang()
                    .ReadString("World", "world_hero_spawn", "Hero Spawn Point")
                    .c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_spawn_help",
        "Teleport moves the hero to the selected spawn point. Manual input expects the game's internal spawn-point name; invalid or unsuitable destinations can leave the hero stuck.").c_str());
    SearchPick pick;
    if (SearchCombo("##hsplist", ListName(holysites_dir, site), [](SearchRows &rows) {
          for (const char *name : szHolySites)
            AddSearchRow(rows, 0, ListName(holysites_dir, name), name);
        }, -1, pick, true))
      site = pick.value;
    if (ImGui::Button(
            GetLang().ReadString("World", "world_teleport", "Teleport").c_str(),
            {-FLT_MIN, 0})) {
      TeleportToSite(site);
    }
    if (m_bForceLoadRegion) {
      ImGui::EndDisabled();
    }
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_reload_region",
                                      "Reload Current Region")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      WorldActions::Queue([](CWorld *) {
        if (CWorldMap *map = CThing::GetWorldMap())
          map->ReloadCurrentRegion();
      });
    }
  }
  if (wrld && ImGui::CollapsingHeader(
                  GetLang().ReadString("World", "world_travel", "Travel").c_str()))
    DrawTravel(wrld);
  if (wrld && ImGui::CollapsingHeader(
                  GetLang().ReadString("World", "world_save_rest", "Saving and Sleep").c_str()))
    DrawSaveAndRest();
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("World", "world_particles", "Particles")
              .c_str())) {
    ImGui::TextWrapped(
        "%s", GetLang()
            .ReadString("World", "world_particles_help",
                        "Typing searches the list of particles, an internal name can be entered too.")
            .c_str());
    static CVector particlePosition = {};
    static std::string particleName;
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
    static SearchList particles;
    SearchPick pick;
    if (SearchCombo(GetLang().ReadString("World", "world_particle_name", "Particle Name").c_str(), particleName,
                    particles.Get([](SearchRows &rows) {
                      for (int i = 0; i < NUM_PARTICLES; ++i)
                        AddSearchRow(rows, i, szParticleList[i], szParticleList[i]);
                    }), -1, pick, true)) {
      particleName = pick.value;
      particleNameError = false;
    }
    ImGui::InputFloat3(
        GetLang()
            .ReadString("World", "world_particle_position", "Particle Position")
            .c_str(),
        &particlePosition.X);
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_particle_get_pos",
                                      "Get Player Position")
                          .c_str())) {
      CThing *playerCharacter = Game::Hero();
      ReadPosition(playerCharacter, particlePosition);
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
      particleNameError = !QueueParticle(particleName, particlePosition, attachType);
    }
    if (particleNameError) {
      ImGui::Text("%s", GetLang()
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
      QueueClearAttachments();
    }
    ImGui::SameLine();
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_destroy_particles",
                                      "Destroy All Created Particles")
                          .c_str(),
                      {260, 25})) {
      QueueDestroyParticles();
    }
  }
}
