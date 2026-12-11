#include "HeroOutfit.h"

#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <vector>

namespace HeroOutfit {

bool Available() {
  // taking off a layer, putting a piece on, rebuilding the model and counting
  // pieces in the clothing inventory
  static const bool matches =
      Memory::MemEquals(0x706640, {0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B, 0xF1, 0x8B}) &&
      Memory::MemEquals(0x706950, {0x83, 0xEC, 0x10, 0x53, 0x55, 0x8B, 0x6C, 0x24}) &&
      Memory::MemEquals(0x707930, {0x56, 0x8B, 0xF1, 0x8A, 0x46, 0x14, 0xA8, 0x01}) &&
      Memory::MemEquals(0x5BDF08, {0x55, 0x8B, 0xEC, 0x51, 0x51, 0x53, 0x56, 0x33});
  return matches;
}

// the same steps as CTCInventoryClothing::SetThingAsWearingClothingSuit, which
// only takes the suits written in the game's definitions
void Wear(CThing *hero, const char *const *pieces, int count) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!Available() || !hero || !defs)
    return;
  void *inventory = hero->GetTC(TCI_INVENTORY_CLOTHING);
  // the appearance component, 0x5E in the game code
  void *appearance = hero->HasTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS)
      ? hero->GetTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS)
      : nullptr;
  if (!inventory || !appearance)
    return;

  std::vector<int> owned;
  for (int i = 0; i < count; ++i) {
    if (!pieces[i])
      continue;
    CCharString name((char *)pieces[i]);
    const int def = defs->GetDefGlobalIndexFromName(&name);
    if (def > 0 && CallMethodAndReturn<int, 0x5BDF08, void *, int>(inventory, def) > 0)
      owned.push_back(def);
  }
  if (owned.empty()) {
    LogInfo("The hero has no piece of the set to wear");
    return;
  }

  const int clothes = 2;
  CallMethod<0x706640, void *, int>(appearance, clothes);
  for (int def : owned)
    CallMethod<0x706950, void *, int>(appearance, def);
  CallMethod<0x707930, void *>(appearance);
  LogInfo("The hero put on %d pieces", static_cast<int>(owned.size()));
}

} // namespace HeroOutfit
