#pragma once

class CThing;

// Clothing the hero can't take off. The game keeps the flag in the definition
// of the piece, so it holds for every copy of it. The saves are not touched.
namespace ClothingLock {

// false if this Fable.exe differs or the definitions are not read yet
bool Available();
// item is an index in giveItems
bool Clothing(int item);
bool Locked(int item);
// saved at once
void SetLocked(int item, bool locked);
// part is WornHideRule::Part
bool Worn(int part);
// index in giveItems of what is worn there, -1 for nothing
int WornItem(int part);
// every worn piece of the part is locked
bool PartLocked(int part);
void SetPartLocked(int part, bool locked);

// From the world update; null hero while the game loads.
void Update(CThing *hero, bool loading);

} // namespace ClothingLock
