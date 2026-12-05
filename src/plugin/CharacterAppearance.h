#pragma once

class CThing;

namespace CharacterAppearance {

enum class ModelResult {
  None,
  Pending,
  Applied,
  Missing,
  NotAnimated,
  NotStatic,
  Incompatible,
  Unavailable,
};

bool RequestBusy();
ModelResult LastModelResult(CThing *thing);
unsigned int BodyModel(CThing *thing);
unsigned int ItemModel(CThing *thing, bool *animated = nullptr);
unsigned int PreviewModel(CThing *thing);
bool RequestModel(CThing *thing, unsigned int model, bool hero, bool custom = false);
bool RequestItemModel(CThing *thing, unsigned int model, bool custom = false);
bool RequestHair(CThing *hero, const char *definition);
void Update(CThing *hero, bool loading, CThing *(*findThing)(CThing *));

} // namespace CharacterAppearance
