#pragma once

class CWorld;
class CThing;

// Weapons the hero can't pick in the weapons screen: NPC versions and Jack of
// Blades' Sword of Aeons. The weapon goes into the inventory by its definition
// if it is not there yet and becomes the active one the same way as when the
// player chooses it, so it is sheathed, drawn and saved by the game.
namespace HeroWeapons {

struct Weapon {
  const char *object;
  const char *name;
  bool ranged;
};

extern const Weapon weapons[];
extern const int numWeapons;

enum class Status { Off, Waiting, Equipped, Drawn, Failed, Unavailable };

void Request(int weapon);
// the last weapon asked for, -1 when none
int Requested();
Status GetStatus();

// the hero's active weapon, may be null
CThing *Active(CThing *hero, bool ranged);

void Update(CWorld *wrld);

} // namespace HeroWeapons
