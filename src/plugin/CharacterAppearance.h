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
// experimental: eye mesh drawn by CTCLook, 0 returns to the creature's own
// and noEyes hides them
constexpr unsigned int noEyes = 0xFFFFFFFF;
unsigned int EyeModel(CThing *thing);
bool RequestEyes(CThing *thing, unsigned int model, bool hero);
void Update(CThing *hero, bool loading, CThing *(*findThing)(CThing *));

} // namespace CharacterAppearance
