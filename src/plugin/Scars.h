#pragma once

// Wounds of the hero and the scars they turn into
namespace Scars {

bool Available();
// wounds and scars on the hero now
int Count();
// takes them all off, the next save of the game keeps it
void Remove();

bool Blocked();
void Block(bool on);

// how much of the scars is seen, see ScarRule.h
int Visibility();
void SetVisibility(int percent);

// from the world update
void Update();

} // namespace Scars
