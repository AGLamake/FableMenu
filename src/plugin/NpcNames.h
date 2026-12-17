#pragma once
#include <string>

class CThing;

// The name over an NPC the hero points at: hidden or replaced, for one NPC or
// for all of them. Kept in FableMenu\npc_names.txt
namespace NpcNames {

// hooks the game, once; false if this Fable.exe differs
bool Install();
bool Supported();
// from the world update: shows a change at once over the NPC the hero points at
void Update();

// shows a change of the groups at once, like Update after Set
void Refresh();
// the group of the NPC hides the name, when nothing of its own is set
bool GroupHides(CThing *npc);
bool Hidden(CThing *npc);
// the own name in UTF-8, empty if the game's name is shown
std::string Own(CThing *npc);
void Set(CThing *npc, bool hidden, const std::string &name);
// the game's name again
void Reset(CThing *npc);
// anything of the NPC is set
bool Changed(CThing *npc);

bool HideAll();
void SetHideAll(bool hide);

} // namespace NpcNames
