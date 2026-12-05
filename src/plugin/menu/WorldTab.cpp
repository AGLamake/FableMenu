#include "MenuCommon.h"

void FableMenu::DrawWorldTab() {
  CPlayer *plr = CMainGameComponent::Get()->GetPlayerManager()->GetMainPlayer();
  CWorld *wrld = CMainGameComponent::Get()->GetWorld();
  if (wrld) {
    ImGui::Separator();
    ImGui::Text(
        GetLang().ReadString("World", "world_settings", "Settings").c_str());
    ImGui::Separator();
    bool *minimap = wrld->GetMinimap();
    if (ImGui::Checkbox(
            GetLang().ReadString("World", "world_minimap", "Minimap").c_str(),
            minimap))
      RememberToggle(RT_MINIMAP, *minimap);
    if (plr) {
      bool &enemies = *(bool *)((int)plr + 0x21B);
      ImGui::Checkbox(
          GetLang().ReadString("World", "world_kill_mode", "Kill Mode").c_str(),
          &enemies);
    }
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_enemy_god_mode", "Enemy God Mode")
                .c_str(),
            &NGlobalConsole::EnemyGodMode))
      RememberToggle(RT_ENEMY_GOD_MODE, NGlobalConsole::EnemyGodMode);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_enemy_god_help",
        "Makes enemies invulnerable. This can prevent combat or quest objectives from being completed.").c_str());
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_land_fishing", "Land Fishing")
                .c_str(),
            &fishingAnywhere)) {
      SetLandFishing(fishingAnywhere);
      RememberToggle(RT_LAND_FISHING, fishingAnywhere);
    }
    ImGui::Separator();
    if (WeatherControlAvailable() && ImGui::CollapsingHeader(
            GetLang().ReadString("World", "world_weather", "Weather").c_str())) {
      static int weatherModes[3] = {};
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
        if (ImGui::BeginCombo(labels[i].c_str(), choices[weatherModes[i]].c_str())) {
          for (int j = 0; j < 3; ++j) {
            if (ImGui::Selectable(choices[j].c_str(), weatherModes[i] == j)) {
              weatherModes[i] = j;
              SetWeatherMode(i, j);
            }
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
        ImGui::Checkbox(
            GetLang().ReadString("World", "world_set_time", "Freeze time").c_str(),
            &ms_bChangeTime);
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
    static int hspID = 0;
    static char hspName[256] = {};
    static bool manualInput = false;

    bool &quest_regions = *(bool *)(0x1375741);
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("World", "world_quest_regions", "Quest Regions")
                .c_str(),
            &quest_regions))
      RememberToggle(RT_QUEST_REGIONS, quest_regions);
    if (ImGui::Checkbox(GetLang()
                            .ReadString("World", "world_disable_bounds",
                                        "Disable Region Bounds")
                            .c_str(),
                        &disableRegionBounds)) {
      SetRegionBoundsDisabled(disableRegionBounds);
      RememberToggle(RT_NO_REGION_BOUNDS, disableRegionBounds);
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_bounds_help",
        "Disables region boundary checks. You may reach unfinished or unloaded areas and become stuck.").c_str());
    ImGui::Separator();
    if (m_bForceLoadRegion) {
      ImGui::BeginDisabled();
    }
    ImGui::Text(GetLang()
                    .ReadString("World", "world_hero_spawn", "Hero Spawn Point")
                    .c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("World", "world_spawn_help",
        "Teleport moves the hero to the selected spawn point. Manual input expects the game's internal spawn-point name; invalid or unsuitable destinations can leave the hero stuck.").c_str());
    if (!manualInput) {
      std::string currentDisplay = szHolySites[hspID];
      auto result = findValue(holysites_dir, szHolySites[hspID]);
      if (!isPairEmpty(result)) {
        currentDisplay = result.second.translate;
      }

      if (ImGui::BeginCombo("##hsplist", currentDisplay.c_str())) {
        for (int n = 0; n < IM_ARRAYSIZE(szHolySites); n++) {
          std::string displayText = szHolySites[n];
          auto result2 = findValue(holysites_dir, szHolySites[n]);
          if (!isPairEmpty(result2)) {
            displayText = result2.second.translate;
          }

          bool is_selected = (hspID == n);
          if (ImGui::Selectable(displayText.c_str(), is_selected))
            hspID = n;
          if (is_selected)
            ImGui::SetItemDefaultFocus();
        }

        ImGui::EndCombo();
      }
    } else {
      ImGui::InputText("##hspname", hspName, sizeof(hspName));
    }
    ImGui::Checkbox(
        GetLang()
            .ReadString("World", "world_manual_input", "Manual Input")
            .c_str(),
        &manualInput);
    if (ImGui::Button(
            GetLang().ReadString("World", "world_teleport", "Teleport").c_str(),
            {-FLT_MIN, 0})) {
      if (ms_bSlowmotion) {
        wrld->GetBulletTime()->m_bActive = 0;
      }

      CCharString hsp_name(manualInput ? hspName : (char *)szHolySites[hspID]);
      wrld->TeleportHeroToHSP(&hsp_name);
    }
    if (m_bForceLoadRegion) {
      ImGui::EndDisabled();
    }
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_reload_region",
                                      "Reload Current Region")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      CWorldMap *map = CThing::GetWorldMap();
      map->ReloadCurrentRegion();
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("World", "world_particles", "Particles")
              .c_str())) {
    ImGui::TextWrapped(
        GetLang()
            .ReadString("World", "world_particles_help",
                        "Particle list is available in Help menu.")
            .c_str());
    static CVector particlePosition = {};
    static char particleName[512];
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
    ImGui::InputText(
        GetLang()
            .ReadString("World", "world_particle_name", "Particle Name")
            .c_str(),
        particleName, sizeof(particleName));
    ImGui::InputFloat3(
        GetLang()
            .ReadString("World", "world_particle_position", "Particle Position")
            .c_str(),
        &particlePosition.X);
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_particle_get_pos",
                                      "Get Player Position")
                          .c_str())) {
      CThing *playerCharacter = CMainGameComponent::Get()
                                    ->GetPlayerManager()
                                    ->GetMainPlayer()
                                    ->GetCharacterThing();
      particlePosition = *playerCharacter->GetPosition();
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
      CCharString ccstrParticle(particleName);
      CParticleEmitterDatabase *emitterDatabase =
          CParticleEmitterDatabase::Get();
      int partId =
          emitterDatabase->GetEmitterTemplateHandleFromName(&ccstrParticle);

      if (partId <= 0) {
        particleNameError = true;
      } else {
        if (particleNameError) {
          particleNameError = false;
        }

        CThing *particleThing =
            CTCDParticleEmitter::Create(partId, &particlePosition, false);
        m_vCreatedParticles.push_back(particleThing);

        if (attachType != -1) {
          CTCDParticleEmitter *particleEmitter =
              (CTCDParticleEmitter *)particleThing->GetTC(TCI_PARTICLE_EMITTER);

          if (attachType == 0) {
            particleEmitter->AttachToCamera(8, 0.0);
          } else if (attachType == 1) {
            CThing *playerCharacter = CMainGameComponent::Get()
                                          ->GetPlayerManager()
                                          ->GetMainPlayer()
                                          ->GetCharacterThing();
            if (playerCharacter) {
              CCharString name("body");
              particleEmitter->AttachToThing(playerCharacter, 10, &name, 0,
                                             0.0);
            }
          }

          m_vAttachedParticles.push_back(particleThing);
        }
      }
    }

    if (particleNameError) {
      ImGui::Text(GetLang()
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
      for (auto attachedParticle : m_vAttachedParticles) {
        if (attachedParticle->isThingAlive()) {
          if (attachedParticle->HasTC(TCI_PARTICLE_EMITTER)) {
            CTCDParticleEmitter *attached =
                (CTCDParticleEmitter *)attachedParticle->GetTC(
                    TCI_PARTICLE_EMITTER);
            attached->ClearAttachments();
          }
        }
      }
      m_vAttachedParticles.clear();
    }
    ImGui::SameLine();
    if (ImGui::Button(GetLang()
                          .ReadString("World", "world_destroy_particles",
                                      "Destroy All Created Particles")
                          .c_str(),
                      {260, 25})) {
      for (auto thing : m_vCreatedParticles) {
        if (thing->isThingAlive()) {
          thing->Kill(false);
        }
      }
      m_vCreatedParticles.clear();
      m_vAttachedParticles.clear();
    }
  }
}
