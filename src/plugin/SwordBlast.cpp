#include "SwordBlast.h"

#include "hooks/HitHook.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <atomic>

namespace SwordBlast {

const Blast blasts[] = {
    // what Jack's own sword and Thunder's are set to
    {"GENERIC_MELEE_STRIKE_EXPLOSION", "jack", "As Jack's sword"},
    {"THING_EXPLOSION_BOMB", "bomb", "Bomb"},
    {"THING_EXPLOSION_BARREL", "barrel", "Barrel"},
    {"THING_EXPLOSION_JACK_DRAGON_BITE", "dragon", "Jack's dragon bite"},
    {"THING_EXPLOSION_SUMMONER_FLAME_SLICE_SPHERICAL", "flame", "Summoner's flame"},
    {"THING_EXPLOSION_SUMMONER_LIGHTNING_GROUND_SMASH", "lightning", "Summoner's lightning"},
    {"THING_EXPLOSION_TWINBLADE_POUND", "pound", "Twinblade's pound"},
};
const int numBlasts = sizeof(blasts) / sizeof(blasts[0]);

namespace {

// creates an explosion thing of a definition at a point
constexpr uintptr_t createExplosion = 0x80C460;

using CreateExplosionFn = CThing *(__fastcall *)(int, const CVector *);

std::atomic<int> chosen{-1};
DWORD lastBlast = 0;

bool HoldsSwordOfAeons(CThing *hero) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  CTCCarrying *carry = hero->HasTC(TCI_CARRYING) ? (CTCCarrying *)hero->GetTC(TCI_CARRYING) : nullptr;
  if (!defs || !carry)
    return false;
  CCharString slotName((char *)"CARRY_SLOT_RIGHT_HAND");
  const int slot = defs->GetDefGlobalIndexFromName(&slotName);
  CThing *weapon = slot >= 0 ? carry->GetThingInCarrySlot(slot) : nullptr;
  if (!weapon)
    return false;
  CDefString name;
  CallMethod<0x4C7CC0, CThing *, CDefString *>(weapon, &name);
  CCharString buffer;
  CDefString::GetString(&buffer, name.tablePos);
  const char *text = buffer.GetStringData();
  return text && strstr(text, "SWORD_OF_AEONS");
}

// whether the hero is one of the two things the hit points at
bool HitByHero(unsigned char *hit, CThing *hero) {
  // the game ignores a hit without this field before reading the pointers
  if (!*reinterpret_cast<int *>(hit + 0x48))
    return false;
  return CallMethodAndReturn<CThing *, 0xA01B50, unsigned char *>(hit + 0x50) == hero ||
         CallMethodAndReturn<CThing *, 0xA01B50, unsigned char *>(hit + 0x58) == hero;
}

void Blow(CVector pos, int blast) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return;
  CCharString name((char *)blasts[blast].def);
  const int def = defs->GetDefGlobalIndexFromName(&name);
  if (def > 0)
    reinterpret_cast<CreateExplosionFn>(createExplosion)(def, &pos);
}

void OnHit(HitHook::Hit &event) {
  CThing *victim = event.victim;
  unsigned char *hit = event.params;
  const int blast = chosen.load();
  if (blast >= 0 && victim && hit && GetTickCount() - lastBlast > 500) {
    CThing *hero = Game::Hero();
    if (hero && victim != hero && HitByHero(hit, hero) && HoldsSwordOfAeons(hero)) {
      lastBlast = GetTickCount();
      const CVector pos = *victim->GetPosition();
      // not from inside the hit itself
      WorldActions::Queue([pos, blast](CWorld *) { Blow(pos, blast); });
      LogInfo("Sword of Aeons blast: %s", blasts[blast].def);
    }
  }
  event.Pass();
}

} // namespace

bool Install() {
  static bool failed = false;
  if (failed)
    return false;
  failed = !Memory::MemEquals(createExplosion, {0xa1, 0x1c, 0x8a, 0x3b, 0x01, 0x53, 0x56, 0x57}) ||
           !HitHook::Add(OnHit);
  if (failed)
    LogWarning("Hit code does not match this Fable.exe, the sword blast is disabled");
  return !failed;
}

void Choose(int blast) { chosen.store(blast < numBlasts ? blast : -1); }
int Chosen() { return chosen.load(); }

} // namespace SwordBlast
