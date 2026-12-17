#pragma once
#include <string>

class CThing;

// Sound events of the game. They are in the bank the game keeps loaded
// everywhere. Play and Stop act on the next step of the game, on the hero.
namespace Sounds {

// false when the game code does not match this Fable.exe
bool Install();
// the bank has the event, false outside a loaded game too
bool Available(const std::string &tag);
void Play(const std::string &tag, bool looped);
// a looped one that was started here and not stopped yet
bool Playing(const std::string &tag);
void Stop(const std::string &tag);
// the ones started by scripts too
void StopAll();

// At once, for the game's own thread: on the thing given, volume 0 to 1. A number
// to stop it by, 0 when it can't be played
unsigned Start(CThing *thing, const std::string &tag, bool looped, float volume);
void StopStarted(unsigned id);


// At once, on the thing given; for the game's own code. The number of the sound,
// or that of no sound
unsigned PlayOn(CThing *thing, const std::string &tag, bool looped);

} // namespace Sounds
