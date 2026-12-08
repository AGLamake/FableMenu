#pragma once
#include <string>

class CThing;
class CWorld;

// The editor's changes of the world, kept in FableMenu\maps\<name>.ini and
// put back as their places load. Placed things never go to the savegame
namespace Placement {

// type is the region list of the thing: 1 for creatures
void Placed(CThing *thing, int type);
void Moved(CThing *thing, int type);
// call before the thing is removed
void Deleted(CThing *thing);

// Once per world update; world is null outside the game
void Update(CWorld *world);

bool Save(const std::string &name);
// Reads the file and puts it in place, even with applying turned off
bool Load(const std::string &name);
bool Exists(const std::string &name);
// The name last saved or loaded
const std::string &Name();
int Count();
bool Unsaved();

} // namespace Placement
