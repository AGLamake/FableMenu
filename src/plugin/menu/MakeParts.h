// The parts of the creature, object, particle and building tools the new menu uses too
#pragma once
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
void QueueObject(int id, const CVector &position);
// attach: -1 nothing, 0 the camera, 1 the hero. False if the game has no such particle
bool QueueParticle(const std::string &name, const CVector &position, int attach);
void QueueClearAttachments();
void QueueDestroyParticles();

// opens the building window and shows the thing in front of the camera
void PlaceByMouse(const BuildList::Item &item, bool creature);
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
