#pragma once
#include "MenuCommon.h"
#include "../GiveAllItems.h"
#include <string>
#include <utility>
#include <vector>

// Parts of the old menu's item blocks that the new menu shows too

// Giving items. The labels stand in the order of the groups; the group of the
// sets only picks one, a set itself is giveSuitGroupBase + its number
extern const int giveCategoryGroups[29];
const std::string *GiveCategoryNames();
std::string GiveSuitName(int suit);
const std::vector<int> &GiveGroupRows(int group);
// the categories as the new menu names them, in the order of GiveKind
extern const char *const giveKindIds[numGiveKinds];
std::string GiveKindName(int kind);

// the item shown in front of the camera
extern bool givePreview;
extern int givePreviewItem;

bool GivingNow();
void StartGiving(CThing *hero, int group, int count = 1);
// canGive adds a button to every row that gives that one entry
// with favorites every row starts with its star
void DrawGiveItems(const std::vector<int> &rows, bool showResult, float height, bool canGive,
                   bool favorites = false);
const char *GiveItemShownName(int index);
// counts of the group and the Stop button while it runs
void DrawGiveSummary(int group, bool showResult);
void WearSuit(int suit);

// Weapon in the hands
CThing *AugmentedWeapon(CThing *hero);
// id and internal name of each augmentation
const std::vector<std::pair<std::string, std::string>> &AugmentationList();
// empty for an empty slot
std::string SlotAugmentation(CTCObjectAugmentations *weapon, int slot);
void AttachAugmentation(CThing *weapon, const char *name, int slot);
void RemoveAugmentation(CThing *weapon, int slot);
void DrawWeaponDamageRows(bool resetButtons);
void DrawSpecialWeapons(const char *ownLabel);
