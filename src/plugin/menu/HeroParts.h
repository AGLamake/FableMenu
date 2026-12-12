#pragma once
#include "MenuCommon.h"
#include "SearchList.h"
#include "../HeroAbilities.h"
#include "../HeroTattoos.h"

// Pieces of the tabbed menu the sections of the new one draw and call too.
// A label other than null replaces the own one and drops the help marker

void DrawHeroHair(CThing *hero, const char *ownLabel);
void DrawHeroHandItem(const char *ownLabel);
std::string TattooName(int card);
void DrawTattooPicker(const HeroTattoos::State &state, const char *ownLabel);
void DrawWornTattoos(const HeroTattoos::State &state, bool removeAll);

std::vector<std::string> EntryNames(const HeroAbilities::Entry *entries, int count);
void DrawAbilityChecks(const HeroAbilities::State &state);
void DrawExpressionChecks(const HeroAbilities::State &state);
void DrawAbilityTable(int ability);
// -1 until something is picked, 0 for the first line
int CreatureCombo(const char *label, int current, SearchList &list, const std::string &first);

std::string EffectName(int handle);
void SaveEffectSwaps();
void DrawSwapList(bool &full);

extern int movementType;
void SetMovementType(int type);

struct AnimationOptions {
  std::string name;
  bool stayOnLastFrame, looping;
  int loops;
  bool useMovement;
  int priority;
  bool wait, usePhysics, allowLooking;
};
void PlayAnimation(CThing *thing, const AnimationOptions &options);
void DropCarried(CThing *thing, bool destroyDropped);
void RespawnHero(const std::string &definition, bool uninit);
