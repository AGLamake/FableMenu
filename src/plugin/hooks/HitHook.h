#pragma once
#include <cstddef>

class CThing;

// The one hook of CThingCreatureBase::OnHit, shared by everyone who wants to
// know about hits. It is enabled while there is a listener.
namespace HitHook {

struct Hit {
  CThing *victim;
  // CHitParameters of the game
  unsigned char *params;
  // on to the next listener and then the game, a listener calls it once
  void Pass();

  int edx;
  size_t next;
};

using Listener = void (*)(Hit &hit);

// false when the game code does not match this Fable.exe; adding a listener
// twice does nothing
bool Add(Listener listener);
void Remove(Listener listener);

} // namespace HitHook
