// The creature list's parts the new menu uses too
#pragma once

class CThing;

// type: -1 all, else in the order of the old tab's filters
bool PassesFilter(CThing *creature, int type);
// from the next world update
void ReplaceDeadCreature(CThing *body);
