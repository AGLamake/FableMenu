#include "Scars.h"

#include "ScarRule.h"
#include "Settings.h"
#include "menu/MenuCommon.h"
#include "../fable/GameAccess.h"
#include "../gui/log.h"
#include <atomic>

namespace Scars {

namespace {

// CTCWound::CWound::GetScarStrength and the two places of Update that draw with it
constexpr uintptr_t getScarStrength = 0x757340;
constexpr uintptr_t scarTextureCall = 0x7575F7;
constexpr uintptr_t scarBumpCall = 0x75761A;
// CTCWound::AddWound, called when a hit leaves a wound
constexpr uintptr_t addWound = 0x757B30;
constexpr uintptr_t addWoundCall = 0x757FEC;
// CTCWound::FrameUpdate takes off the wounds marked as dead
constexpr uintptr_t frameUpdate = 0x757760;

// CTCWound: its thing and the head of the list of CWound
constexpr int woundsOwner = 0x4;
constexpr int woundsList = 0x10;
// in CWound
constexpr int woundDead = 0x40;
constexpr int woundDrawn = 0x41;
// the game keeps 16
constexpr int maxWounds = 64;

struct Node {
  Node *next;
  Node *prev;
  unsigned char wound[0x44];
};

using StrengthFn = float(__fastcall *)(void *);
using AddWoundFn = void(__fastcall *)(void *, int, int);

std::atomic<bool> blocked{false};
std::atomic<bool> removing{false};
std::atomic<int> count{0};
// the percent the scars on the hero were last drawn with
int drawn = ScarRule::gamePercent;
bool installed = false;

unsigned char *HeroWounds() {
  CThing *hero = Game::Hero();
  return hero ? reinterpret_cast<unsigned char *>(hero->GetTC(TCI_WOUND)) : nullptr;
}

template <typename Fn> int ForEachWound(unsigned char *wounds, Fn fn) {
  Node *head = wounds ? *reinterpret_cast<Node **>(wounds + woundsList) : nullptr;
  int found = 0;
  for (Node *node = head ? head->next : nullptr; node && node != head && found < maxWounds; node = node->next) {
    fn(node->wound);
    ++found;
  }
  return found;
}

float __fastcall ScarStrength(void *wound) {
  const float strength = reinterpret_cast<StrengthFn>(getScarStrength)(wound);
  bool heros = false;
  ForEachWound(HeroWounds(), [&](unsigned char *each) { heros = heros || each == wound; });
  return heros ? ScarRule::Strength(strength, SettingsMgr->iScarVisibility) : strength;
}

void __fastcall AddWound(void *wounds, int edx, int location) {
  CThing *hero = Game::Hero();
  if (blocked && hero && *reinterpret_cast<CThing **>(static_cast<unsigned char *>(wounds) + woundsOwner) == hero)
    return;
  reinterpret_cast<AddWoundFn>(addWound)(wounds, edx, location);
}

void Install() {
  if (installed || !Available())
    return;
  Memory::VP::InjectHook(scarTextureCall, ScarStrength);
  Memory::VP::InjectHook(scarBumpCall, ScarStrength);
  Memory::VP::InjectHook(addWoundCall, AddWound);
  installed = true;
}

} // namespace

bool Available() {
  static const bool matches =
      Memory::MemEquals(getScarStrength, {0x8B, 0x41, 0x28, 0x8B, 0x51, 0x20, 0x83, 0xEC, 0x08}) &&
      Memory::MemEquals(scarTextureCall, {0xE8, 0x44, 0xFD, 0xFF, 0xFF}) &&
      Memory::MemEquals(scarBumpCall, {0xE8, 0x21, 0xFD, 0xFF, 0xFF}) &&
      Memory::MemEquals(addWound, {0x83, 0xEC, 0x4C, 0x53, 0x55, 0x56, 0x8B, 0xE9}) &&
      Memory::MemEquals(addWoundCall, {0xE8, 0x3F, 0xFB, 0xFF, 0xFF}) &&
      Memory::MemEquals(frameUpdate, {0x51, 0x55, 0x8B, 0xE9, 0x8B, 0x45, 0x04});
  static bool logged = false;
  if (!installed && !matches && !logged) {
    LogWarning("Wound code does not match this Fable.exe, scars are left alone");
    logged = true;
  }
  return installed || matches;
}

int Count() { return count; }

void Remove() { removing = true; }

bool Blocked() { return blocked; }

void Block(bool on) { blocked = on && Available(); }

int Visibility() { return SettingsMgr->iScarVisibility; }

void SetVisibility(int percent) {
  SettingsMgr->iScarVisibility = ScarRule::Percent(percent);
  SettingsMgr->SaveScarVisibility();
}

void Update() {
  const int percent = SettingsMgr->iScarVisibility;
  if (blocked || percent != ScarRule::gamePercent)
    Install();

  unsigned char *wounds = Available() ? HeroWounds() : nullptr;
  const bool remove = removing.exchange(false);
  // a scar that has healed is drawn once, ask for it again
  const bool redraw = wounds && percent != drawn;
  count = ForEachWound(wounds, [&](unsigned char *wound) {
    if (remove)
      wound[woundDead] = 1;
    else if (redraw)
      wound[woundDrawn] = 0;
  });
  if (redraw)
    drawn = percent;
}

} // namespace Scars
