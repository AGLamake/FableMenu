#include "WeaponDamage.h"

#include "menu/MenuCommon.h"
#include "InputLimits.h"
#include "../gui/log.h"
#include "../helper/InstallHook.h"
#include <map>
#include <mutex>

namespace WeaponDamage {

namespace {

// CThingGameObject::GetMeleeHitParameters and GetShotHitParameters, called for the thing that was hit
constexpr uintptr_t meleeHit = 0x838BC0;
constexpr uintptr_t shotHit = 0x838EC0;
// CHitParameters::SetDamage, both use it once
constexpr uintptr_t setDamage = 0x868CA0;

// CTCShotDefinitionBase: pointers to the shooter and the weapon
constexpr int shotShooter = 0x28;
constexpr int shotWeapon = 0x30;

using MeleeHitFn = void(__fastcall *)(CThing *, int, void *, CThing *, CThing *, const CVector *, const CVector *,
                                      void *);
using ShotHitFn = void(__fastcall *)(CThing *, int, void *, CThing *, const CVector *, void *);
using SetDamageFn = void(__fastcall *)(void *, int, int, float);
MeleeHitFn originalMeleeHit = nullptr;
ShotHitFn originalShotHit = nullptr;
SetDamageFn originalSetDamage = nullptr;

// the hit being filled in
void *currentHit = nullptr;
float currentFactor = 1.0f;

std::mutex mutex;
// by definition
std::map<int, float> multipliers;

std::string WeaponName(CThing *weapon) {
  const CDefString def = weapon->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, def.tablePos);
  const char *name = buffer.GetStringData();
  return name ? name : "";
}

float Factor(CThing *hitter, CThing *weapon) {
  if (!hitter || !weapon || hitter == weapon || hitter != Game::Hero())
    return 1.0f;
  return Get(weapon);
}

class HitScope {
public:
  HitScope(void *hit, float factor) : hit(currentHit), factor(currentFactor) {
    currentHit = hit;
    currentFactor = factor;
  }
  ~HitScope() {
    currentHit = hit;
    currentFactor = factor;
  }

private:
  void *hit;
  float factor;
};

void __fastcall MeleeHit(CThing *victim, int edx, void *location, CThing *hitter, CThing *weapon,
                         const CVector *position, const CVector *direction, void *hit) {
  HitScope scope(hit, Factor(hitter, weapon));
  originalMeleeHit(victim, edx, location, hitter, weapon, position, direction, hit);
}

void __fastcall ShotHit(CThing *victim, int edx, void *location, CThing *shot, const CVector *position, void *hit) {
  float factor = 1.0f;
  if (shot && shot->HasTC(TCI_SHOT_DEFINITION)) {
    if (auto *component = reinterpret_cast<unsigned char *>(shot->GetTC(TCI_SHOT_DEFINITION)))
      factor = Factor(CallMethodAndReturn<CThing *, 0xA01B50, unsigned char *>(component + shotShooter),
                      CallMethodAndReturn<CThing *, 0xA01B50, unsigned char *>(component + shotWeapon));
  }
  HitScope scope(hit, factor);
  originalShotHit(victim, edx, location, shot, position, hit);
}

void __fastcall SetDamage(void *hit, int edx, int type, float damage) {
  originalSetDamage(hit, edx, type, hit == currentHit ? damage * currentFactor : damage);
}

bool CodeMatches() {
  return Memory::MemEquals(meleeHit, {0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x14, 0x56, 0x57}) &&
         Memory::MemEquals(shotHit, {0x83, 0xec, 0x0c, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x20}) &&
         Memory::MemEquals(setDamage, {0xd9, 0x05, 0x3c, 0xba, 0x29, 0x01, 0x83, 0xec, 0x10});
}

template <typename Fn> bool Hook(const char *name, uintptr_t target, Fn detour, Fn &original) {
  return InstallHook(name, reinterpret_cast<void *>(target), reinterpret_cast<void *>(detour),
                     reinterpret_cast<void **>(&original));
}

} // namespace

static_assert(TCI_SHOT_DEFINITION == 0x77, "the shot component has moved");

bool Install() {
  static bool tried = false, installed = false;
  if (tried)
    return installed;
  tried = true;
  // the last one matters, the other two do nothing without it
  installed = CodeMatches() && Hook("Melee hit", meleeHit, &MeleeHit, originalMeleeHit) &&
              Hook("Shot hit", shotHit, &ShotHit, originalShotHit) &&
              Hook("Hit damage", setDamage, &SetDamage, originalSetDamage);
  if (!installed)
    LogWarning("Hit code does not match this Fable.exe, the weapon damage stays");
  return installed;
}

float Get(CThing *weapon) {
  if (!weapon)
    return 1.0f;
  const int def = weapon->GetDefIndex();
  std::lock_guard<std::mutex> lock(mutex);
  const auto found = multipliers.find(def);
  if (found != multipliers.end())
    return found->second;

  float value = 1.0f;
  const std::string name = WeaponName(weapon);
  if (!name.empty()) {
    CIniReader user((char *)MOD_USER_INI);
    if (!InputLimits::Accept(user.ReadFloat("WeaponDamage", name.c_str(), 1.0f), 0.0f, maxMultiplier, value))
      value = 1.0f;
  }
  multipliers[def] = value;
  return value;
}

void Set(CThing *weapon, float multiplier) {
  if (!weapon || !InputLimits::Accept(multiplier, 0.0f, maxMultiplier, multiplier))
    return;
  std::lock_guard<std::mutex> lock(mutex);
  multipliers[weapon->GetDefIndex()] = multiplier;
}

void Save(CThing *weapon) {
  if (!weapon)
    return;
  const std::string name = WeaponName(weapon);
  if (name.empty())
    return;
  const float value = Get(weapon);
  CIniReader user((char *)MOD_USER_INI);
  user.WriteFloat("WeaponDamage", name.c_str(), value);
  LogInfo("Damage of %s: x%g", name.c_str(), value);
}

} // namespace WeaponDamage
