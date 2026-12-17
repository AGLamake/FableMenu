#pragma once
#include "MenuCommon.h"

// What both cards do to a thing, run from the next world update
namespace ThingActions {

bool CanTake(CThing *object);
void AddToInventory(CThing *object);

void ChangeBrain(CThing *creature, const std::string &brain);
void ChangeCombatStyle(CThing *creature, const std::string &style);
void ChangeFaction(CThing *creature, int faction);
// -1 for one the game does not name
int FactionOf(CThing *creature);
std::string CombatStyle(CThing *creature);
void ResetModes(CThing *creature);

// right hand, left hand and the two places on the back
constexpr int hands = 4;
constexpr int bothHands = hands;
const std::string &HandName(int hand);
// the shown name of what is held, empty for nothing
std::string Held(CThing *creature, int hand);
// weapons, then the things the hero can hold; those go into a hand only
const std::vector<std::string> &HoldChoices();
const char *ChoiceName(int choice);
bool ChoiceIsWeapon(int choice);
// into one of the hands, or bothHands
void Hold(CThing *creature, int hand, int choice);
void Empty(CThing *creature, int hand);

bool CanFightWith(CThing *creature, int choice);
void FightWith(CThing *creature, int choice);

void Marry(CThing *creature);
void MakeMarryable(CThing *creature);
// marrying this one can crash the game
bool OddSpouse(CThing *creature);

struct Look {
  int alpha = 255;
  float colour[4] = {1, 1, 1, 1};
  bool highlight = false;
  float highlightColour[4] = {1, 1, 1, 1};
  float scale = 1.0f;
};
// only the parts named, the rest stays as the game has it
enum LookPart { lookAlpha = 1, lookColour = 2, lookHighlight = 4, lookScale = 8, lookAll = 15 };
void ApplyLook(CThing *thing, const Look &look, int parts = lookAll);

// which of HoldChoices() is in the hand, -1 for none of them
int HeldChoice(CThing *creature, int hand);
// sums and controls of the dowry, nothing for one who has none
void DrawDowry(CThing *creature);

const std::string &AttitudeName(int attitude);
int DeedCount();
// the key of the text in lang.ini
const char *DeedKey(int deed);
const char *AttitudeKey(int attitude);
const std::string &DeedName(int deed);
void DoDeed(CThing *creature, int deed);
void DrawChestKeys(CThing *chest);

} // namespace ThingActions
