#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../../CameraFovRule.h"
#include "../../EditorCamera.h"
#include "../../FirstPerson.h"
#include "../../FollowCamera.h"
#include "../../FreeCamera.h"
#include "../../menu/CameraParts.h"
#include <cmath>

// Free camera, field of view, invisible walls and the camera's place

namespace {

const unsigned flags = FnInGame | FnPinnable;

bool HasCamera() { return TheCamera != nullptr; }
bool HeadCamera() { return FirstPerson::headCamera; }
// the game's own camera has its own speed
bool OwnSpeed() { return GetMenu().m_nFreeCameraMode != FREE_CAMERA_ORIGINAL; }

int CameraMode() {
  GetMenu().RestoreCameraMode();
  return GetMenu().m_nFreeCameraMode;
}

// in the order of eFreeCameraType
std::vector<std::string> CameraModes() {
  std::vector<std::string> modes = {GetLang().ReadString("Camera", "cam_original", "Original"),
                                    GetLang().ReadString("Camera", "cam_custom", "Custom (Recommended)")};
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
      When(OwnSpeed, FnNumber("camspeed", flags, EditorCamera::minSpeed, EditorCamera::maxSpeed, 5.0f,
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

      Option("fovon", flags, &FableMenu::m_bCustomCameraFOV),
      // as in the game until it is moved, moving it turns the switch on
      When(HasCamera, FnSlider("fov", flags | FnTyped, CameraFovRule::minDegrees, CameraFovRule::maxDegrees, 1.0f,
                               [] {
                                 if (FableMenu::m_bCustomCameraFOV && FableMenu::m_fCameraFov > 0.0f)
                                   return FableMenu::m_fCameraFov;
                                 return TheCamera ? CameraFovRule::Start(TheCamera->FOV) : 0.0f;
                               },
                               [](float degrees) {
                                 if (!std::isfinite(degrees))
                                   return;
                                 FableMenu::m_fCameraFov = degrees;
                                 FableMenu::m_bCustomCameraFOV = true;
                               })),

      FnToggle("walls", flags | FnDev, [] { return GetMenu().m_bShowNavWalls; },
               [](bool on) { GetMenu().m_bShowNavWalls = on; }),

      When(FollowCamera::Available, FnSlider("cdist", flags | FnTyped, FollowCamera::minDistance,
                                             FollowCamera::maxDistance, 0.1f, FollowCamera::Distance,
                                             FollowCamera::SetDistance)),
      When(FollowCamera::Available, FnSlider("cheight", flags | FnTyped, -FollowCamera::maxHeight,
                                             FollowCamera::maxHeight, 0.1f, FollowCamera::Height,
                                             FollowCamera::SetHeight)),
      When(FollowCamera::Available, FnSlider("cside", flags | FnTyped, -FollowCamera::maxSide,
                                             FollowCamera::maxSide, 0.1f, FollowCamera::Side,
                                             FollowCamera::SetSide)),
      When(FollowCamera::Available, FnToggle("ctilt", flags, FollowCamera::FreeTilt, FollowCamera::SetFreeTilt)),
      When(FollowCamera::Available, FnButton("creset", flags | FnHotkey, FollowCamera::Reset)),

      FnToggle("fphead", flags | FnDev, HeadCamera, [](bool on) { FirstPerson::headCamera = on; }),
      When(HeadCamera, FnSlider("fpahead", flags | FnDev, -0.5f, 1.0f, 0.05f,
                                [] { return FirstPerson::ahead; },
                                [](float ahead) { FirstPerson::ahead = ahead; })),
      When(HeadCamera, FnSlider("fpabove", flags | FnDev, -0.5f, 0.5f, 0.05f,
                                [] { return FirstPerson::above; },
                                [](float above) { FirstPerson::above = above; })),

      Option("campos", flags, &FableMenu::m_bCustomCameraPos),
      FnVector("camxyz", FnInGame,
               [](float *at) { memcpy(at, &GetMenu().camPos.X, 3 * sizeof(float)); },
               [](const float *at) { memcpy(&GetMenu().camPos.X, at, 3 * sizeof(float)); }),

      FnBlock("~buildlink", FnInGame, Building),
      When([] { return FreeCamera::EditorMode(); }, Option("buildwin", flags, &buildWindowOpen)),
  });
}
