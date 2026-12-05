#pragma once

class CThing;

namespace CharacterAppearance {

unsigned int BodyModel(CThing *thing);
unsigned int PreviewModel(CThing *thing);
bool RequestModel(CThing *thing, unsigned int model, bool hero);
bool RequestHair(CThing *hero, const char *definition);
void Update(CThing *hero, bool loading, CThing *(*findNpc)(CThing *));

} // namespace CharacterAppearance
