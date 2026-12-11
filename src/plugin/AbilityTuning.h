#pragma once
#include "AbilityValues.h"

// Numbers of the hero's abilities, by ability level: damage, radius, mana and
// so on. They are in the game's definitions, so an enemy using the same ability
// gets them too. Kept in user.ini.
namespace AbilityTuning {

bool Failed();
// false until the definitions are read, the first call asks for that
bool Ready();

// the rest is for when it is ready

int ParamCount();
// false when the number was not found in the game
bool Usable(int param);
// index in HeroAbilities::abilities
int Ability(int param);
const char *Key(int param);
const char *Name(int param);
// 1 when the number is the same for all levels
int Levels(int param);
bool Whole(int param);
float SliderMin(int param);
float SliderMax(int param);

// the game's own value
float Original(int param, int level);
float Value(int param, int level);
void Choose(int param, int level, float value);
// to user.ini
void Save(int param, int level);

// the ability whose creature can be picked, see GhostCreatures.h
bool Summons(int ability);

// for one ability, or all of them when it is -1
bool AnyChosen(int ability);
void Reset(int ability);

// from the world update
void Update(bool loading);

} // namespace AbilityTuning
