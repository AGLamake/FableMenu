#include "FirstPerson.h"
#include "HeadCameraRule.h"
#include "Menu.h"
#include "../fable/ThingComponents/Look.h"
#include "../utils/MemoryMgr.h"
#include "menu/MenuCommon.h"

namespace FirstPerson {

bool headCamera = false;
float ahead = 0.25f;
float above = 0.1f;

namespace {

constexpr uintptr_t getHeadLocation = 0x751B30;

bool loading = false;
// where the game had its camera, it works from there the next frame
CCamera *moved = nullptr;
CVector own;

bool CodeMatches() {
  static const bool matches =
      Memory::MemEquals(getHeadLocation, {0xa0, 0x1b, 0xae, 0x3b, 0x01, 0x84, 0xc0, 0x74});
  return matches;
}

} // namespace

void Restore(CCamera *camera) {
  if (moved == camera)
    camera->pos = own;
  moved = nullptr;
}

void Place(CCamera *camera) {
  if (!headCamera || loading || !CodeMatches())
    return;
  CPlayer *player = Game::MainPlayer();
  if (!player)
    return;
  // inventory, talks and cutscenes keep the game's camera, this menu does not:
  // the sliders are set with it open
  const EPlayerMode mode = player->GetCurrentMode();
  const bool menuOnly = mode == PLAYER_MODE_FREEZE_CONTROLS && GetMenu().m_bFrozeControls &&
                        !player->HasMode(PLAYER_MODE_CUT_SCENE);
  if (mode != PLAYER_MODE_CONTROL_CREATURE && !menuOnly)
    return;
  CThing *hero = player->GetCharacterThing();
  if (!hero || !hero->HasTC(TCI_LOOK))
    return;
  CVector head;
  reinterpret_cast<CTCLook *>(hero->GetTC(TCI_LOOK))->GetHeadLocation(&head);
  const HeadCameraRule::Point at = HeadCameraRule::Place(
      {head.X, head.Y, head.Z}, {camera->forward.X, camera->forward.Y, camera->forward.Z}, ahead, above);
  own = camera->pos;
  moved = camera;
  camera->pos.X = at.x;
  camera->pos.Y = at.y;
  camera->pos.Z = at.z;
}

void Update(CWorld *wrld) {
  loading = !wrld || wrld->isLoadRegion() || wrld->isLoadSave();
  if (wrld && wrld->isLoadSave())
    headCamera = false;
  if (loading)
    moved = nullptr;
}

} // namespace FirstPerson
