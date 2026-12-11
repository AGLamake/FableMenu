#pragma once
#include "AbilityValues.h"

// Numbers of the hero's abilities, by ability level: arrows, strikes and how
// long ghost swords stay. They are in the game's definitions, so an enemy using
// the same ability gets them too. Kept in user.ini.
namespace AbilityTuning {

bool Failed();
// false until the definitions are read, the first call asks for that
bool Ready();

// the game's own value
int Original(int kind, int level);
// 0 when the game's own value is used
int Chosen(int kind, int level);
void Choose(int kind, int level, int value);
bool AnyChosen();
void Reset();
void Save();

// from the world update
void Update(bool loading);

} // namespace AbilityTuning
