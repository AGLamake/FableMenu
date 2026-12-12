#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../../CodePatches.h"
#include "../../EditorCamera.h"
#include "../../FreeCamera.h"
#include "../../menu/CameraParts.h"

// Free camera, field of view, invisible walls and the camera's place

namespace {

const unsigned flags = FnInGame | FnPinnable;

bool HasCamera() { return TheCamera != nullptr; }
bool CustomFov() { return TheCamera && FableMenu::m_bCustomCameraFOV; }
// the game's own camera has its own speed
bool OwnSpeed() { return GetMenu().m_nFreeCameraMode != FREE_CAMERA_ORIGINAL; }

int CameraMode() {
  GetMenu().RestoreCameraMode();
  if (GetMenu().m_nFreeCameraMode == FREE_CAMERA_EDITOR && !DeveloperMode())
    GetMenu().m_nFreeCameraMode = FREE_CAMERA_CUSTOM;
  return GetMenu().m_nFreeCameraMode;
}

// in the order of eFreeCameraType
std::vector<std::string> CameraModes() {
  std::vector<std::string> modes = {GetLang().ReadString("Camera", "cam_original", "Original"),
                                    GetLang().ReadString("Camera", "cam_custom", "Custom (Recommended)")};
  if (DeveloperMode())
    modes.push_back(GetLang().ReadString("Camera", "cam_editor", "Editor camera"));
  return modes;
}

// the building window of the editor camera and how that camera is flown
void Building(const std::string &) {
  DrawFunction("buildwin");
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", GetLang().ReadString("Camera", "cam_editor_help",
      "Hold the right mouse button to turn the camera; the cursor stays free for the menu. Shift flies faster, the mouse wheel changes the speed. Moving keys are the same. With the menu open, a click on a thing in the world selects it and opens its card; its arrows and rings move and turn it (W/E switch, Ctrl+Z undoes).").c_str());
  ImGui::PopTextWrapPos();
}

} // namespace

void RegisterCameraSection() {
  RegisterFunctions({
      FnToggle("freecam", flags | FnHotkey,
               [] { return FableMenu::ms_bFreeCam && FableMenu::m_bCustomCameraPos; }, SetFlying),
      When(OwnSpeed, FnNumber("camspeed", flags, EditorCamera::minSpeed, EditorCamera::maxSpeed, 10.0f,
                              [] { return GetMenu().m_fFreeCamSpeed; },
                              [](float speed) { GetMenu().m_fFreeCamSpeed = speed; })),
      FnChoice("cammode", flags, CameraModes, CameraMode,
               [](int mode) {
                 GetMenu().m_nFreeCameraMode = mode;
                 SettingsMgr->SaveCameraMode(mode);
               }),
      When(HasCamera, FnButton("tpcam", flags | FnHotkey,
                               [] {
                                 CThing *hero = Game::Hero();
                                 if (hero && TheCamera)
                                   QueueMove(hero, TheCamera->pos);
                               })),

      When([] { return CodePatches::Available(CodePatches::CameraFov); },
           Option("fovon", flags, &FableMenu::m_bCustomCameraFOV)),
      When(CustomFov, FnSlider("fov", flags, 1.0f, 170.0f, 1.0f,
                               [] { return TheCamera ? TheCamera->FOV : 0.0f; },
                               [](float fov) {
                                 if (TheCamera)
                                   TheCamera->FOV = fov;
                               })),
      FnToggle("walls", flags | FnDev, [] { return GetMenu().m_bShowNavWalls; },
               [](bool on) { GetMenu().m_bShowNavWalls = on; }),

      Option("campos", flags, &FableMenu::m_bCustomCameraPos),
      FnVector("camxyz", FnInGame,
               [](float *at) { memcpy(at, &GetMenu().camPos.X, 3 * sizeof(float)); },
               [](const float *at) { memcpy(&GetMenu().camPos.X, at, 3 * sizeof(float)); }),

      FnBlock("~buildlink", FnInGame | FnDev, Building),
      When([] { return FreeCamera::EditorMode(); }, Option("buildwin", flags | FnDev, &buildWindowOpen)),
  });
}
