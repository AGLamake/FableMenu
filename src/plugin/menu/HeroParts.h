#pragma once
#include "MenuCommon.h"
#include "SearchList.h"
#include "../HeroAbilities.h"
#include "../HeroHands.h"
#include "../ItemModels.h"
#include "../HeroTattoos.h"

// Pieces of the tabbed menu the sections of the new one draw and call too.
// A label other than null replaces the own one and drops the help marker

// the looks of the weapon in one of the carry slots, four for the hero
struct WeaponLook {
  CThing *weapon;
  unsigned int source;
  FableItems::ItemGroup group;
  std::string ownName;
};
bool FindWeaponLook(CThing *holder, bool hero, int slot, WeaponLook &look);
std::string WeaponModelName(const FableItems::ItemModel &model);
std::string SpecialWeaponName(int weapon);
std::string HandItemName(int item);
std::string ShieldName(const HeroHands::Look &shield);

struct EyeMesh {
  unsigned int id;
  const char *key;
  const char *name;
};
extern const EyeMesh eyeMeshes[];
extern const int numEyeMeshes;

std::vector<EPlayerMode> CurrentPlayerModes(CPlayer *player);
extern const char *const heroDefinitions[4];

// what is chosen in the pickers of the hero's look
void SelectAnimation(const std::string &name);
void SelectCharacter(const std::string &definition);
void SelectPlayerMode(int mode);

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
int CreatureCombo(const char *label, int current, SearchList &list, const std::string &first,
                  const char *favorites = nullptr, bool crashing = false);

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
