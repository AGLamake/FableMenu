#pragma once

class CThing;

// Any creature of the game instead of the swords of the Ghost Sword spell
namespace GhostCreatures {

// index of a creature definition, 0 for the swords
void Choose(int def);
int Chosen();
// user.ini
void Load();
void Save();

// false when the game code does not match this Fable.exe
bool Install();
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
  bool active = false;
  int before = 0;
};

} // namespace GhostCreatures
