#pragma once
#include <string>

class CThing;

// The text of signs, gravestones and other things the hero reads. All strings are UTF-8
namespace ReadableText {

bool Is(CThing *thing);
// What the thing keeps: the name of a game text or the text itself
std::string Tag(CThing *thing);
// What the player would read
std::string Shown(const std::string &tag);
// Some things leave reading to their quest
bool ReadByQuest(CThing *thing);

// Writes the thing only. False if it cannot be read
bool Write(CThing *thing, const std::string &tag);
// The player's own text, kept with the layout
void Set(CThing *thing, const std::string &text);
// The tag the thing had before that, false if its text is the game's own
bool Original(CThing *thing, std::string &tag);
void Restore(CThing *thing);

} // namespace ReadableText
