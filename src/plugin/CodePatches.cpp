#include "CodePatches.h"
#include "../gui/log.h"
#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace CodePatches {

namespace {

struct Site {
  uintptr_t address;
  std::vector<uint8_t> original;
  std::vector<uint8_t> patched;
};

struct Patch {
  const char *name;
  std::vector<Site> sites;
};

// Bytes after the changed ones are there to tell the right place from a
// look-alike; they are the same on both sides.
const Patch patches[Count] = {
    // the clock's store of the new time
    {"FreezeTime", {{0x6BBA58, {0xD9, 0x56, 0x08}, {0x90, 0x90, 0x90}}}},
    // cmp eax, 2 on the number of bodyguards
    {"NoBodyguardsLimit", {{0xE60689, {0x83, 0xF8, 0x02}, {0x83, 0xF8, 0xFF}}}},
    // region load: skip the fade out and take the screen as faded
    {"ForceLoadRegion",
     {{0x4A411E, {0x75, 0x2C, 0x68, 0x00, 0x00, 0x80, 0xBF}, {0x74, 0x2C, 0x68, 0x00, 0x00, 0x80, 0xBF}},
      {0x4A415D, {0x00, 0x8A, 0x85, 0x2C, 0x01}, {0x01, 0x8A, 0x85, 0x2C, 0x01}}}},
    {"NoSlotsLimit", {{0x766D88, {0x7D, 0x38}, {0x90, 0x90}}}},
    {"LandFishing", {{0x7F0210, {0x74, 0x57}, {0x75, 0x57}}}},
    {"NoRegionBounds", {{0x81F3F6, {0x8A, 0x44}, {0xB0, 0x01}}}},
    // dead creatures stay: the jump to the decay code is always taken
    {"NoCreatureDecay", {{0x8362EA, {0x0F, 0x85}, {0x0F, 0x84}}}},
    // SaveGameState variable reset
    {"HideAutoSave", {{0x4A073B, {0x00, 0xE8, 0x7F, 0x14, 0x54, 0x00}, {0x01, 0xE8, 0x7F, 0x14, 0x54, 0x00}}}},
    // CTCSummonableCreature::OnDie: skip the call that turns the minion into the killed creature
    {"KeepSummon", {{0x79C3CA, {0xE8, 0x81, 0xF2, 0xFF, 0xFF}, {0x83, 0xC4, 0x0C, 0x90, 0x90}}}},
    // CTCSpecialAbilities::SetupAssassinRush: always go on as if there is nobody to aim at
    {"RushNoTarget",
     {{0x72CAD1, {0x0F, 0x84, 0x81, 0x00, 0x00, 0x00}, {0xE9, 0x82, 0x00, 0x00, 0x00, 0x90}}}},
    // CCreatureAction_DropWeapon::DropWeapon: a weapon with a sheath is dropped too, not put away
    {"DropSheathed", {{0x845D86, {0x0F, 0x85, 0xAB, 0x00, 0x00, 0x00}, {0x0F, 0x84, 0xAB, 0x00, 0x00, 0x00}}}},
    {"TakeStockItems",
     {// CTCShop::AddSaleItem: the goods keep their action
      {0x773538, {0x74, 0x09, 0x6A, 0x0D}, {0x75, 0x09, 0x6A, 0x0D}},
      // CThingFilter_IsValidTargetForPlayerCreature: goods are targets without the steal expression
      {0x808F64, {0x0F, 0x84, 0xAC, 0x00, 0x00, 0x00}, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}},
      {0x808F6E, {0x0F, 0x84, 0xA2, 0x00, 0x00, 0x00}, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}},
      // CTargetPointFilter_IsStealableStockItem and the two places it is inlined: never drops them
      {0x8092BD, {0xB0, 0x01, 0x5E, 0xC2, 0x04, 0x00}, {0xB0, 0x00, 0x5E, 0xC2, 0x04, 0x00}},
      {0x809DD6, {0x75, 0x3D, 0x8B, 0xCF}, {0x90, 0x90, 0x8B, 0xCF}},
      {0x80A009, {0x75, 0x63, 0x83, 0xC6, 0x1C}, {0x90, 0x90, 0x83, 0xC6, 0x1C}},
      // use of an object: one held by a stand but with no action for that crashed, now its usual one is taken
      {0x62B6B1, {0x74, 0x43, 0x8D, 0x54, 0x24, 0x0C}, {0x74, 0x65, 0x8D, 0x54, 0x24, 0x0C}}}},
    // CPlayer::InitCharacterAs: a new character even while the old one is there
    {"ReinitCharacter", {{0x48A0A6, {0x74, 0x0C, 0x8B, 0x44}, {0x75, 0x0C, 0x8B, 0x44}}}},
    // the two ends of the function choosing how the hero moves: jog and run
    {"WalkMovement",
     {{0x6AB514, {0xB8, 0x04, 0x00, 0x00, 0x00, 0x5B}, {0xB8, 0x02, 0x00, 0x00, 0x00, 0x5B}},
      {0x6AB5BC, {0xB8, 0x03, 0x00, 0x00, 0x00, 0x5F}, {0xB8, 0x02, 0x00, 0x00, 0x00, 0x5F}}}},
    {"JogMovement", {{0x6AB5BC, {0xB8, 0x03, 0x00, 0x00, 0x00, 0x5F}, {0xB8, 0x04, 0x00, 0x00, 0x00, 0x5F}}}},
    {"RunMovement", {{0x6AB514, {0xB8, 0x04, 0x00, 0x00, 0x00, 0x5B}, {0xB8, 0x03, 0x00, 0x00, 0x00, 0x5B}}}},
};

enum class Check { Unknown, Matches, Differs };

struct State {
  Check check = Check::Unknown;
  bool on = false;
};

State states[Count];

bool Reads(const Site &site, const std::vector<uint8_t> &bytes) {
  return std::memcmp(reinterpret_cast<const void *>(site.address), bytes.data(), bytes.size()) == 0;
}

// All sites must hold their original bytes or all their patched ones, so a
// patch left half done is not taken as ours.
void Verify(Id id) {
  State &state = states[id];
  const Patch &patch = patches[id];
  bool original = true;
  bool patched = true;
  for (const Site &site : patch.sites) {
    original = original && Reads(site, site.original);
    patched = patched && Reads(site, site.patched);
  }
  if (original || patched) {
    state.check = Check::Matches;
    state.on = patched && !original;
    return;
  }
  state.check = Check::Differs;
  LogWarning("Code for %s does not match this Fable.exe, the option is disabled", patch.name);
}

void Write(const Site &site, const std::vector<uint8_t> &bytes) {
  void *target = reinterpret_cast<void *>(site.address);
  DWORD old;
  if (!VirtualProtect(target, bytes.size(), PAGE_EXECUTE_READWRITE, &old))
    return;
  std::memcpy(target, bytes.data(), bytes.size());
  VirtualProtect(target, bytes.size(), old, &old);
  FlushInstructionCache(GetCurrentProcess(), target, bytes.size());
}

} // namespace

bool Available(Id id) {
  if (id < 0 || id >= Count)
    return false;
  if (states[id].check == Check::Unknown)
    Verify(id);
  return states[id].check == Check::Matches;
}

bool Set(Id id, bool on) {
  if (!Available(id))
    return false;
  State &state = states[id];
  if (state.on == on)
    return true;
  for (const Site &site : patches[id].sites)
    Write(site, on ? site.patched : site.original);
  state.on = on;
  return true;
}

} // namespace CodePatches
