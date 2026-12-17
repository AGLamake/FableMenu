// The parts of the creature, object, particle and building tools the new menu uses too
#pragma once
#include <functional>
#include "MenuCommon.h"
#include "../BuildList.h"

struct SpawnRequest {
  int id;
  int count;
  CVector position;
  // the faction is set
  bool advanced;
  bool follower;
  std::string faction;
};

// all of these act from the next world update
void QueueSpawn(const SpawnRequest &request);
// the faction and the company of the request on a creature just made
void SetUpSpawned(CThing *creature, CThing *hero, const SpawnRequest &request);
void QueueObject(int id, const CVector &position);
// attach: -1 nothing, 0 the camera, 1 the hero. False if the game has no such particle
bool QueueParticle(const std::string &name, const CVector &position, int attach);
// at once, on the game thread; null if it was not made, known is false for a
// name the game has no particle of
CThing *CreateEffectNow(const std::string &name, const CVector &position, bool &known);
void QueueClearAttachments();
void QueueDestroyParticles();

// opens the building window; the preview goes after the mouse over the ground
// until a click leaves it there for the arrows
void PlaceByMouse(const BuildList::Item &item, bool creature);
bool BuildAiming();
// the ground point under the mouse, settle leaves the preview there
void AimBuildGhost(const CVector &at, bool settle);
// Waits for a click on the ground under the editor camera and hands that point
// over, once. Esc or leaving the camera drops it
void PickGround(std::function<void(const CVector &)> picked);
bool PickingGround();
void StopPickingGround();
// the menu is closed or the editor camera is off
void StopWorldPick();
// how the preview of the building window stands
float &BuildDistance();
float &BuildHeading();
bool BuildFollows();
void SetBuildFollows(bool follow);

// the settings of the editor's arrows and rings
int GizmoMode(); // 0 move, 1 turn
void SetGizmoMode(int mode);
bool &GizmoLocal();
bool &GizmoSnap();
float &GizmoMoveStep();
float &GizmoAngleStep();
bool CanUndoMove();
void UndoMove();
