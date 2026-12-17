#include "HeroOpinion.h"
#include "HeroOpinionRule.h"
#include "../core.h"
#include "../fable/GameAccess.h"
#include "../fable/ScriptInterface.h"
#include "../fable/Thing.h"
#include "../fable/ThingComponents/Enemy.h"
#include <Windows.h>
#include <array>
#include <cmath>
#include <map>

namespace HeroOpinion {

namespace {

// the masks as the character's own nature has them, by the uid of the thing
struct Own {
  std::array<unsigned char, HeroOpinionRule::attitudes> mask;
  int fixed;
};
std::map<unsigned long long, Own> owned;

unsigned long long Uid(const CThing *thing) {
  return *reinterpret_cast<const unsigned long long *>(reinterpret_cast<const char *>(thing) + 0x18);
}

unsigned char *Component(CThing *creature) {
  if (!creature || creature == Game::Hero())
    return nullptr;
  return reinterpret_cast<unsigned char *>(creature->GetTC(TCI_CREATURE_OPINION_OF_HERO));
}

// CTCCreatureOpinionOfHero: the allowed attitudes are a byte vector at +0x24
unsigned char *Mask(unsigned char *component) {
  unsigned char *first = *reinterpret_cast<unsigned char **>(component + 0x24);
  unsigned char *last = *reinterpret_cast<unsigned char **>(component + 0x28);
  return first && last - first >= HeroOpinionRule::attitudes ? first : nullptr;
}

// what is added to the hero's own five, at +0x48
float *Offsets(unsigned char *component) { return *reinterpret_cast<float **>(component + 0x48); }

// the list of passing changes at +0x338, the game drops those with no time left
void StopPassing(unsigned char *component) {
  struct Node {
    Node *next, *previous;
  };
  Node *head = *reinterpret_cast<Node **>(component + 0x338);
  if (!head)
    return;
  int guard = 1000;
  for (Node *node = head->next; node != head && guard--; node = node->next)
    for (int offset : {0x10, 0x14, 0x1C})
      *reinterpret_cast<int *>(reinterpret_cast<unsigned char *>(node) + offset) = 0;
}

CGameScriptInterface *Script() {
  CWorld *world = Game::World();
  return world ? world->GetScriptInterface() : nullptr;
}

CTCEnemy *Enemy(CThing *creature) {
  if (!creature || creature == Game::Hero())
    return nullptr;
  return reinterpret_cast<CTCEnemy *>(creature->GetTC(TCI_ENEMY));
}

} // namespace

bool Has(CThing *creature) { return Script() && Component(creature); }

float Value(CThing *creature, int opinion) {
  CGameScriptInterface *script = Script();
  return script ? script->EntityGetOpinionOfPlayer(creature, (EOpinion)opinion) : 0.0f;
}

void SetValue(CThing *creature, int opinion, float value) {
  unsigned char *component = Component(creature);
  float *offsets = component ? Offsets(component) : nullptr;
  if (!offsets || opinion < 0 || opinion >= OPINION_LAST || !Script())
    return;
  // the game clips the sum, so one step may fall short
  for (int step = 0; step < 4; ++step) {
    const float current = Value(creature, opinion);
    if (std::fabs(current - value) < 0.005f)
      return;
    offsets[opinion] = HeroOpinionRule::Shifted(offsets[opinion], current, value);
  }
}

int Fixed(CThing *creature) {
  unsigned char *component = Component(creature);
  unsigned char *mask = component ? Mask(component) : nullptr;
  const auto found = mask ? owned.find(Uid(creature)) : owned.end();
  if (found == owned.end())
    return 0;
  // a loaded game brings the character's own mask back
  if (HeroOpinionRule::Only(mask) != found->second.fixed) {
    owned.erase(found);
    return 0;
  }
  return found->second.fixed;
}

void Fix(CThing *creature, int attitude) {
  unsigned char *component = Component(creature);
  unsigned char *mask = component ? Mask(component) : nullptr;
  if (!mask)
    return;
  const bool fixed = Fixed(creature) != 0;
  if (HeroOpinionRule::Feeling(attitude)) {
    if (!fixed) {
      Own own;
      std::copy(mask, mask + HeroOpinionRule::attitudes, own.mask.begin());
      own.fixed = attitude;
      owned[Uid(creature)] = own;
    }
    owned[Uid(creature)].fixed = attitude;
    HeroOpinionRule::Allow(mask, attitude);
  } else if (fixed) {
    const auto found = owned.find(Uid(creature));
    std::copy(found->second.mask.begin(), found->second.mask.end(), mask);
    owned.erase(found);
  }
}

void Forget(CThing *creature) {
  unsigned char *component = Component(creature);
  if (!component)
    return;
  Fix(creature, 0);
  SetEnemy(creature, false);
  StopPassing(component);
  if (float *offsets = Offsets(component))
    for (int i = 0; i < OPINION_LAST; ++i)
      offsets[i] = 0.0f;
  // CTCCreatureOpinionOfHero::DecriminaliseAllKnownCrimes
  CallMethod<0x684050, void *>(component);
}

bool CanFight(CThing *creature) { return Game::Hero() && Enemy(creature); }

bool IsEnemy(CThing *creature) {
  CTCEnemy *enemy = Enemy(creature);
  CThing *hero = Game::Hero();
  return enemy && hero && enemy->IsEnemyOf(hero);
}

void SetEnemy(CThing *creature, bool fight) {
  CTCEnemy *enemy = Enemy(creature);
  CThing *hero = Game::Hero();
  if (!enemy || !hero)
    return;
  if (fight) {
    enemy->RemoveAlly(hero);
    enemy->AddEnemy(hero);
    return;
  }
  enemy->RemoveEnemyThing(hero);
  // an enemy by faction stays one, only an ally of its own does not
  if (enemy->IsEnemyOf(hero))
    enemy->AddAlly(hero);
  if (unsigned char *component = Component(creature))
    // CTCCreatureOpinionOfHero::SetHeroOpinionEnemy
    CallMethod<0x6815D0, void *, bool>(component, false);
}

} // namespace HeroOpinion
