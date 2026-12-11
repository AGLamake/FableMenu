#pragma once

class CThing;

// Creatures the Ghost Sword spell can call instead of its swords
namespace GhostCreatures {

struct Creature {
  const char *def;
  const char *key;
  const char *name;
  // the one the Summon spell gives it, null keeps its own
  const char *brain;
};

extern const Creature creatures[];
extern const int numCreatures;

// -1 for the swords
void Choose(int creature);
int Chosen();
// user.ini
void Load();
void Save();

// false when the game code does not match this Fable.exe
bool Available();
// CTCGhostSword::AddSword makes the chosen creature while this lives, and what
// it made is set up at the end
class Call {
public:
  explicit Call(unsigned char *ghostSword);
  ~Call();
  Call(const Call &) = delete;
  Call &operator=(const Call &) = delete;

private:
  int Count() const;

  unsigned char *sword;
  int creature = -1;
  int before = 0;
};

} // namespace GhostCreatures
