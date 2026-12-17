#pragma once
#include "NpcGroupRule.h"
#include <string>
#include <vector>

class CThing;

// Groups of creatures made by the player: a name, the experience for the kill
// and the name over the creature, the same for all members. The order of the
// settings is the creature's own, the group's, the kind's. Kept in
// FableMenu\npc_groups.txt
namespace NpcGroups {

// a copy, the groups change from other threads
std::vector<NpcGroupRule::Group> List();
// 0 when the name is empty or taken
int Create(const std::string &name);
bool Rename(int id, const std::string &name);
void Remove(int id);
// the creature goes to the group, 0 takes it out
void Assign(CThing *creature, int id);
// 0 when the creature is in none
int GroupOf(CThing *creature);

// -1 for the kind's
void SetXp(int id, int xp);
void SetHideName(int id, bool hide);
void SetOwnName(int id, const std::string &name);

// what the group of the creature gives, -1 when it gives nothing
int Xp(unsigned long long uid, int def);
bool AnyXp();
NpcNameRule::Show Name(unsigned long long uid, int def, std::string &name);

// members that left or lost their experience: the creature gets its orbs as it
// had them before, once. Taken from the world update
std::vector<NpcGroupRule::Member> TakeReleased();

} // namespace NpcGroups
