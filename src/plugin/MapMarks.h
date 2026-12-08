#pragma once

class CThing;
class CWorld;

// Mini-map marks on creatures and objects: the pinned ones and, if wanted,
// those whose cards are open
namespace MapMarks {

// called while the card of a thing is shown
void Seen(CThing *thing);
bool Pinned(CThing *thing);
void Pin(CThing *thing, bool pin);

void Update(CWorld *wrld);

} // namespace MapMarks
