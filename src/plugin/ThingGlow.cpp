#include "ThingGlow.h"
#include "../fable/Thing.h"
#include "../core.h"

namespace ThingGlow {

namespace {

// colour and the two strengths of the targeting cursor, one per kind of target
struct Look {
  float first, second;
  unsigned long colour;
};

template <class T> bool Read(const char *def, int offset, int index, T &value) {
  const T *first = *(const T *const *)(def + offset);
  const T *last = *(const T *const *)(def + offset + 4);
  if (!first || index >= last - first)
    return false;
  value = first[index];
  return true;
}

bool CursorLook(Look &look) {
  // CPlayerGui::PeekGuiDef
  const char *def = CallAndReturn<const char *, 0x438570>();
  if (!def)
    return false;
  // plain targets first, the other two if the game does not light those
  for (int kind = 0; kind < 3; ++kind)
    if (Read(def, 0x878, kind, look.colour) && Read(def, 0x890, kind, look.first) &&
        Read(def, 0x8A8, kind, look.second) && (look.first > 0 || look.second > 0))
      return true;
  return false;
}

void *Appearance(CThing *thing) { return thing->GetTC(TCI_GRAPHIC_APPEARANCE_NEW); }

} // namespace

void On(CThing *thing, const void *owner) {
  Look look;
  void *appearance = Appearance(thing);
  if (!appearance || !CursorLook(look))
    return;
  // CTCGraphicAppearance::SetAsHighlighted, at the cursor's priority
  CallMethod<0x4C04C0, void *, float, float, const unsigned long *, bool, bool, int, const void *>(
      appearance, look.first, look.second, &look.colour, true, true, 3, owner);
}

void Off(CThing *thing, const void *owner) {
  // CTCGraphicAppearance::ClearMeshEffect
  if (void *appearance = Appearance(thing))
    CallMethod<0x4BFE20, void *, const void *>(appearance, owner);
}

} // namespace ThingGlow
