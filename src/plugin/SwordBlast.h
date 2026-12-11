#pragma once

// An explosion wherever the hero hits a creature with the Sword of Aeons.
// The blast is one of the game's own and hurts everyone around, the hero too.
namespace SwordBlast {

struct Blast {
  const char *def;
  const char *key;
  const char *name;
};

extern const Blast blasts[];
extern const int numBlasts;

// false when the game code does not match this Fable.exe
bool Install();

// -1 turns it off
void Choose(int blast);
int Chosen();

} // namespace SwordBlast
