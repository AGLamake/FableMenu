#pragma once

class CThing;

namespace CharacterAppearance {

enum class ModelResult {
  None,
  Pending,
  Applied,
  Missing,
  NotAnimated,
  Incompatible,
  Unavailable,
};

bool RequestBusy();
ModelResult LastModelResult(CThing *thing);
unsigned int BodyModel(CThing *thing);
unsigned int PreviewModel(CThing *thing);
bool RequestModel(CThing *thing, unsigned int model, bool hero, bool custom = false);
bool RequestHair(CThing *hero, const char *definition);
void Update(CThing *hero, bool loading, CThing *(*findNpc)(CThing *));

} // namespace CharacterAppearance
