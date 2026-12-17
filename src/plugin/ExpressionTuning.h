#pragma once
#include "ExpressionRule.h"

// How the expressions of the hero look and how people take them. The numbers
// are in the game's definitions. Kept in user.ini.
namespace ExpressionTuning {

bool Failed();
// false until the definitions are read, the first call asks for that
bool Ready();
// reads them at once, only on the game thread
bool Prepare();

// the rest is for when it is ready

// whether people take the expression for anything on its own
bool Reacts(int expression);
// whether its gesture can be changed or borrowed
bool Gestures(int expression);

// ExpressionRule::own, none or the place of another expression
int Reaction(int expression);
void SetReaction(int expression, int choice);
int Gesture(int expression);
void SetGesture(int expression, int choice);

// for one expression, or all of them when it is -1
bool AnyChosen(int expression);
void Reset(int expression);

// from the world update
void Update(bool loading);

} // namespace ExpressionTuning
