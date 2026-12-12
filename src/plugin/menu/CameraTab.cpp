#include "MenuCommon.h"
#include "CameraParts.h"
#include "../EditorCamera.h"
#include "../../fable/GameAccess.h"

void SetFlying(bool fly) {
  GetMenu().RestoreCameraMode();
  if (GetMenu().m_nFreeCameraMode == FREE_CAMERA_EDITOR && !DeveloperMode())
    GetMenu().m_nFreeCameraMode = FREE_CAMERA_CUSTOM;
  FableMenu::ms_bFreeCam = FableMenu::m_bCustomCameraPos = fly;
}

void FableMenu::DrawCameraTab() {
  if (TheCamera) {
    ImGui::Checkbox(
        GetLang()
            .ReadString("Camera", "cam_set_position", "Set Camera Position")
            .c_str(),
        &m_bCustomCameraPos);
    ImGui::InputFloat3(
        GetLang().ReadString("Camera", "cam_xyz", "X | Y | Z").c_str(),
        &camPos.X);

    {
      PatchGuard guard(CodePatches::CameraFov);
      ImGui::Checkbox(
          GetLang().ReadString("Camera", "cam_set_fov", "Set FOV").c_str(),
          &m_bCustomCameraFOV);
    }

    if (m_bCustomCameraFOV)
      LimitedFloat(
          GetLang().ReadString("Camera", "cam_fov", "FOV").c_str(),
          &TheCamera->FOV, 0.01f, 170.0f);
    ImGui::Separator();
  }

  ImGui::Checkbox(
      GetLang().ReadString("Camera", "cam_free_camera", "Free Camera").c_str(),
      &ms_bFreeCam);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Camera", "cam_free_help",
      "Lets the camera move independently of the hero. The custom mode uses configurable controls; enable Set Camera Position if prompted.").c_str());
  if (ms_bFreeCam) {
    ImGui::Separator();
    if (!m_bCustomCameraPos)
      ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f),
                         "%s", GetLang()
                             .ReadString("Camera", "cam_warn_set_pos",
                                         "Check \"Set Camera Position\"!")
                             .c_str());

    ImGui::Text("%s", GetLang()
                    .ReadString("Camera", "cam_free_type", "Free Camera Type")
                    .c_str());
    ImGui::Separator();
    RestoreCameraMode();
    if (ImGui::RadioButton(
            GetLang()
                .ReadString("Camera", "cam_custom", "Custom (Recommended)")
                .c_str(),
            &m_nFreeCameraMode, FREE_CAMERA_CUSTOM))
      SettingsMgr->SaveCameraMode(m_nFreeCameraMode);
    ImGui::SameLine();
    ShowHelpMarker(
        GetLang()
            .ReadString("Camera", "cam_custom_help",
                        "A custom free camera implementation, uses NUMPAD keys "
                        "by default to move the camera. Mouse and key settings "
                        "can be changed in the Settings menu.")
            .c_str());
    if (ImGui::RadioButton(
            GetLang().ReadString("Camera", "cam_original", "Original").c_str(),
            &m_nFreeCameraMode, FREE_CAMERA_ORIGINAL))
      SettingsMgr->SaveCameraMode(m_nFreeCameraMode);
    if (DeveloperMode()) {
      if (ImGui::RadioButton(GetLang().ReadString("Camera", "cam_editor", "Editor camera").c_str(),
                             &m_nFreeCameraMode, FREE_CAMERA_EDITOR))
        SettingsMgr->SaveCameraMode(m_nFreeCameraMode);
      ImGui::SameLine();
      ShowHelpMarker(GetLang().ReadString("Camera", "cam_editor_help",
          "Hold the right mouse button to turn the camera; the cursor stays free for the menu. Shift flies faster, the mouse wheel changes the speed. Moving keys are the same. With the menu open, a click on a thing in the world selects it and opens its card; its arrows and rings move and turn it (W/E switch, Ctrl+Z undoes).").c_str());
      if (m_nFreeCameraMode == FREE_CAMERA_EDITOR) {
        ImGui::Checkbox(GetLang().ReadString("Build", "open", "Building window").c_str(), &buildWindowOpen);
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("Build", "open_help",
            "Search objects and creatures, see the chosen one in front of the camera and place it. Placed things are kept in a layout file, not in the savegame.").c_str());
      }
    } else if (m_nFreeCameraMode == FREE_CAMERA_EDITOR) {
      m_nFreeCameraMode = FREE_CAMERA_CUSTOM;
    }
    if (DeveloperMode()) {
      ImGui::Checkbox(GetLang().ReadString("Camera", "cam_walls", "Show invisible walls").c_str(),
                      &m_bShowNavWalls);
      ImGui::SameLine();
      ShowHelpMarker(GetLang().ReadString("Camera", "cam_walls_help",
          "Red lines mark where the hero is stopped with nothing to be seen there, 9 m around. Walls at things and drops of the ground are left out; near large objects one may be missed. The lines stay with the menu closed.").c_str());
    } else {
      m_bShowNavWalls = false;
    }
    if (m_nFreeCameraMode != FREE_CAMERA_ORIGINAL) {
      ImGui::Separator();
      LimitedFloat(
          GetLang()
              .ReadString("Camera", "cam_speed", "Free Camera Speed")
              .c_str(),
          &m_fFreeCamSpeed, EditorCamera::minSpeed, EditorCamera::maxSpeed);
    }

    ImGui::Separator();
  }

  if (ImGui::Button(GetLang()
                        .ReadString("Camera", "cam_teleport_player",
                                    "Teleport Player To Camera Location")
                        .c_str(),
                    {-FLT_MIN, 0})) {
    CThing *t = Game::Hero();
    if (t && TheCamera)
      QueueMove(t, TheCamera->pos);
  }
}
