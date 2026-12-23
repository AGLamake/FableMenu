#include "HeroShape.h"

#include "NpcModels.h"
#include "../core.h"
#include "../fable/FCore.h"
#include "../fable/GameDefinitionManager.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <atomic>

namespace HeroShape {
namespace {

constexpr uintptr_t getDef = 0x9AD9E0;
constexpr uintptr_t getMorphDef = 0x787060;
constexpr uintptr_t addMorph = 0x786670;
constexpr uintptr_t removeMorphs = 0x786580;
// our morphs are a group of their own, the game removes them by this number
constexpr int group = 0x464D4E55;

// layout of CTCSkeletalMorph
struct Entry {
  int group;
  int name;
  float weight;
};

std::atomic<bool> enabled{false};
std::atomic<bool> eyesEnabled{false};
// CThingCreatureDef::EyeGraphic, its mesh comes first
constexpr int eyeGraphic = 0x10E;
// RenderSizeX of CThingCreatureDef::Graphic and the copy CTCGraphicAppearance takes
constexpr int graphicSize = 0x108;
constexpr int appearanceSize = 0x4C;

struct Morphs {
  unsigned char unk[0x10];
  Entry *begin;
  Entry *end;
};

bool CodeMatches() {
  return Memory::MemEquals(getMorphDef, {0x51, 0x56, 0x57, 0x6a, 0xff}) &&
         Memory::MemEquals(addMorph, {0x83, 0xec, 0x0c, 0x8b, 0x44, 0x24, 0x10}) &&
         Memory::MemEquals(removeMorphs, {0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x14});
}

bool HasOurs(CTCBase *component) {
  const auto *morphs = reinterpret_cast<const Morphs *>(component);
  for (const Entry *entry = morphs->begin; entry != morphs->end; ++entry)
    if (entry->group == group)
      return true;
  return false;
}

const char *DefinitionOf(unsigned int model) {
  for (const auto &npc : NpcModels::models)
    if (npc.id == model)
      return npc.definition;
  return nullptr;
}

bool SaneSize(float size) { return size >= 0.05f && size <= 20.0f; }

// the caller releases it
unsigned char *CreatureDef(const char *definition) {
  auto *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return nullptr;
  CCharString name(const_cast<char *>(definition));
  const int index = defs->GetDefGlobalIndexFromName(&name);
  if (index <= 0)
    return nullptr;
  unsigned char *creature = nullptr;
  CallMethod<getDef, CGameDefinitionManager *, unsigned char **, int>(defs, &creature, index);
  return creature;
}

int Add(CTCBase *component, const char *definition) {
  unsigned char *creature = CreatureDef(definition), *shape = nullptr;
  if (creature)
    CallMethodAndReturn<bool, getMorphDef, unsigned char *, unsigned char **>(creature, &shape);

  int count = 0;
  if (shape) {
    // CSkeletalMorphDef::SkeletalMorphs
    const int *begin = *reinterpret_cast<int **>(shape + 0x28);
    const int *end = *reinterpret_cast<int **>(shape + 0x2c);
    for (const int *it = begin; it != end; ++it, ++count) {
      CCharString morph;
      CDefString::GetString(&morph, *it);
      CallMethod<addMorph, CTCBase *, int, CCharString *, float>(component, group, &morph, 1.0f);
    }
  }
  Release(shape);
  Release(creature);
  return count;
}

} // namespace

unsigned char *Creature(unsigned int model) {
  const char *definition = DefinitionOf(model);
  return definition ? CreatureDef(definition) : nullptr;
}

// definitions are counted references
void Release(unsigned char *def) {
  if (!def || --*reinterpret_cast<long *>(def + 4) != 0)
    return;
  typedef void(__thiscall * FreeType)(void *);
  (*reinterpret_cast<FreeType **>(def))[1](def);
}

bool Enabled() { return enabled; }

void SetEnabled(bool on) { enabled = on; }

bool EyesEnabled() { return eyesEnabled; }

void SetEyesEnabled(bool on) { eyesEnabled = on; }

float Size(CThing *hero, unsigned int model) {
  static unsigned int known = 0;
  static float size = 1.0f;
  const auto *body = NpcModels::Find(model);
  if (!hero || !body || (!enabled && !body->beast))
    return 1.0f;
  if (model != known) {
    known = model;
    size = 1.0f;
    unsigned char *creature = CreatureDef(body->definition);
    const auto *appearance = reinterpret_cast<char *>(hero->GetTC(TCI_GRAPHIC_APPEARANCE_NEW));
    if (creature && appearance) {
      const float wanted = *reinterpret_cast<float *>(creature + graphicSize);
      const float own = *reinterpret_cast<const float *>(appearance + appearanceSize);
      if (SaneSize(wanted) && SaneSize(own))
        size = wanted / own;
      LogInfo("Size of %s: %.2f, the hero %.2f", body->definition, wanted, own);
    }
    Release(creature);
  }
  return size;
}

unsigned int Eyes(unsigned int model) {
  // asked on every update, the definition is read once per model
  static unsigned int known = 0, eyes = 0;
  if (!eyesEnabled || !model)
    return 0;
  if (model != known) {
    known = model;
    eyes = 0;
    const char *definition = DefinitionOf(model);
    unsigned char *creature = definition ? CreatureDef(definition) : nullptr;
    if (creature) {
      eyes = *reinterpret_cast<unsigned int *>(creature + eyeGraphic);
      LogInfo("Eyes of %s: mesh %u", definition, eyes);
    }
    Release(creature);
  }
  return eyes;
}

void Update(CThing *hero, unsigned int model) {
  static const bool matches = CodeMatches();
  static CThing *shapedHero = nullptr;
  static unsigned int shapedModel = 0;
  static int added = 0;

  if (!enabled)
    model = 0;
  auto *component = hero && matches ? hero->GetTC(TCI_SKELETAL_MORPH) : nullptr;
  if (!component) {
    shapedHero = nullptr;
    return;
  }

  // ours can also come back with a loaded save, without the body they belong to
  const bool present = HasOurs(component);
  const bool done = hero == shapedHero && model == shapedModel && present == (added > 0);
  if (done || (!model && !present))
    return;

  if (present)
    CallMethod<removeMorphs, CTCBase *, int>(component, group);
  const char *definition = model ? DefinitionOf(model) : nullptr;
  added = definition ? Add(component, definition) : 0;
  shapedHero = hero;
  shapedModel = model;
  if (definition)
    LogInfo("Body shape of %s: %d morphs", definition, added);
}

} // namespace HeroShape
