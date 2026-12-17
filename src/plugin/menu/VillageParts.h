// The village parts the new menu uses too
#pragma once
#include "MenuCommon.h"

void DrawGuardTiers(const CGuardRespawns &respawns);

// a kind of villager of a village
struct Resident {
  int def;
  std::string internal, name;
  int here;
  bool on;
};
void ListResidents(CTCVillage *village, std::vector<Resident> &residents);
