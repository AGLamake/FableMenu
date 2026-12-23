#include "HeroSize.h"

#include "menu/MenuCommon.h"
#include "HeroWeapons.h"
#include "InputLimits.h"
#include <atomic>
#include <map>

namespace HeroSize {

namespace {

constexpr uintptr_t setScale = 0x4BFA50;
// CThing
constexpr int thingUid = 0x18;
// CTCGraphicAppearance, the game doesn't save it
constexpr int appearanceScale = 0x34;

std::atomic<float> heroSize{1.0f};
std::atomic<float> weaponSize{1.0f};
std::atomic<float> bodySize{1.0f};

struct Scaled {
  unsigned __int64 uid;
  // the game's own scale and the one set here
  float own;
  float set;
};
// stays through loading: the hero keeps the scale when the region changes
std::map<CTCGraphicAppearance *, Scaled> scaled;

float ReadSize(CIniReader &user, const char *key) {
  float size = 1.0f;
  if (!InputLimits::Accept(user.ReadFloat("HeroSize", key, 1.0f), minSize, maxSize, size))
    size = 1.0f;
  return size;
}

void Load() {
  static const bool loaded = [] {
    CIniReader user((char *)MOD_USER_INI);
    heroSize = ReadSize(user, "Hero");
    weaponSize = ReadSize(user, "Weapon");
    return true;
  }();
  (void)loaded;
}

void Apply(CThing *thing, float size) {
  if (!thing || !thing->HasTC(TCI_GRAPHIC_APPEARANCE_NEW))
    return;
  auto *appearance = (CTCGraphicAppearance *)thing->GetTC(TCI_GRAPHIC_APPEARANCE_NEW);
  if (!appearance)
    return;
  const float current = *reinterpret_cast<float *>(reinterpret_cast<char *>(appearance) + appearanceScale);
  const auto uid = *reinterpret_cast<unsigned __int64 *>(reinterpret_cast<char *>(thing) + thingUid);

  auto found = scaled.find(appearance);
  // another thing in the same memory
  if (found != scaled.end() && found->second.uid != uid) {
    scaled.erase(found);
    found = scaled.end();
  }
  if (found == scaled.end()) {
    if (size == 1.0f)
      return;
    found = scaled.insert({appearance, {uid, current, current}}).first;
  }
  Scaled &entry = found->second;
  // the game has changed it since
  if (current != entry.set)
    entry.own = current;
  entry.set = entry.own * size;
  if (current != entry.set)
    appearance->SetScale(entry.set);
  if (size == 1.0f)
    scaled.erase(found);
}

void SetSize(std::atomic<float> &target, float size) {
  if (InputLimits::Accept(size, minSize, maxSize, size))
    target = size;
}

} // namespace

bool Available() {
  static const bool matches =
      Memory::MemEquals(setScale, {0x51, 0x8b, 0x44, 0x24, 0x08, 0x57, 0x8b, 0xf9, 0x89, 0x47, 0x34});
  return matches;
}

float Hero() {
  Load();
  return heroSize;
}

float Weapon() {
  Load();
  return weaponSize;
}

void SetHero(float size) { SetSize(heroSize, size); }
void SetWeapon(float size) { SetSize(weaponSize, size); }
void SetBody(float size) { SetSize(bodySize, size); }

void Save() {
  CIniReader user((char *)MOD_USER_INI);
  user.WriteFloat("HeroSize", "Hero", heroSize);
  user.WriteFloat("HeroSize", "Weapon", weaponSize);
}

void Update(CThing *hero, bool loading) {
  if (loading || !hero || !Available())
    return;
  Load();
  Apply(hero, heroSize * bodySize);
  Apply(HeroWeapons::Active(hero, false), weaponSize);
  Apply(HeroWeapons::Active(hero, true), weaponSize);
}

} // namespace HeroSize
