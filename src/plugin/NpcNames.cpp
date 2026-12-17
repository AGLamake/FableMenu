#include "NpcNames.h"

#include "NpcNameRule.h"
#include "NpcGroups.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include "../helper/InstallHook.h"
#include "../utils/ModPaths.h"
#include "../fable/Pointer.h"
#include <atomic>
#include <fstream>
#include <mutex>
#include <sstream>

namespace NpcNames {
namespace {

// CTCTargetingPlayer::SetPTargetedThing, and the call in it that gives the name to the interface
constexpr uintptr_t setTargeted = 0x802E00;
constexpr uintptr_t setNameCall = 0x8031C7;
// CPlayerGui::SetNPCNameDisplay
constexpr uintptr_t setNameDisplay = 0x4379D0;
// CTCHasName::GetNPCNameAndFullTitle
constexpr uintptr_t getName = 0x7F4B60;
// CWideString from a string
constexpr uintptr_t makeString = 0x99B6B0;
constexpr uintptr_t playerGui = 0x13B8790;
constexpr int thingUid = 0x18;

using SetTargetedFn = void(__fastcall *)(void *, int, CThing *);
using SetNameFn = void(__fastcall *)(void *, int, CWideString *);
SetTargetedFn originalSetTargeted = nullptr;
SetNameFn setName = reinterpret_cast<SetNameFn>(setNameDisplay);

NpcNameRule::Table table;
std::mutex mutex;
bool loaded = false;
bool installed = false;

// what the hero points at, the game's weak pointer is nulled when it goes. Never
// freed, the game is gone by the time it could be
CIntelligentPointer *targeted = nullptr;
// the thing whose name the game is giving just now
CThing *naming = nullptr;
std::atomic<bool> refresh{false};

std::string FilePath() { return GetModDir() + "npc_names.txt"; }

// call with the mutex taken
void Load() {
  if (loaded)
    return;
  loaded = true;
  std::ifstream file(FilePath(), std::ios::binary);
  if (!file)
    return;
  std::stringstream text;
  text << file.rdbuf();
  table = NpcNameRule::Parse(text.str());
}

void Save() {
  const std::string text = NpcNameRule::Serialize(table);
  std::ofstream file(FilePath(), std::ios::binary | std::ios::trunc);
  if (!file || !file.write(text.data(), text.size()))
    LogWarning("Cannot save the names of NPCs");
  refresh = true;
}

uint64_t Uid(const CThing *npc) {
  return *reinterpret_cast<const uint64_t *>(reinterpret_cast<const char *>(npc) + thingUid);
}

std::wstring ToWide(const std::string &text) {
  const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, NULL, 0);
  if (size <= 1)
    return L"";
  std::wstring result(size, 0);
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &result[0], size);
  result.resize(size - 1);
  return result;
}

// the game's own constructor, the string must be a new one
void Make(CWideString *result, const std::string &name) {
  CallMethod<makeString, CWideString *, const wchar_t *>(result, ToWide(name).c_str());
}

NpcNameRule::Show Decide(CThing *npc, std::string &name) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  const uint64_t uid = Uid(npc);
  const int def = npc->GetDefIndex();
  const NpcNameRule::Show own = NpcNameRule::Decide(table, uid, def, name);
  // the name of the creature itself first, then of its group
  if (own != NpcNameRule::Show::Game || NpcNameRule::Find(table, uid, def))
    return own;
  return NpcGroups::Name(uid, def, name);
}

// the name goes to the interface, the game's own one is changed on the way
void __fastcall SetNameOf(void *gui, int edx, CWideString *shown) {
  std::string name;
  if (naming && Decide(naming, name) != NpcNameRule::Show::Game) {
    CWideString own;
    Make(&own, name);
    setName(gui, edx, &own);
    return;
  }
  setName(gui, edx, shown);
}

void __fastcall SetTargeted(void *component, int edx, CThing *thing) {
  naming = thing;
  if (targeted)
    targeted->Set(thing);
  else
    targeted = new CIntelligentPointer(thing);
  originalSetTargeted(component, edx, thing);
  naming = nullptr;
}

// the name the game gives to a thing it can name
bool GameName(CThing *npc, CWideString *result) {
  void *component = npc->GetTC(TCI_HAS_NAME);
  // the conditions of SetPTargetedThing
  if (!component || !(*reinterpret_cast<const unsigned *>(reinterpret_cast<char *>(npc) + 0x40) & 0x1000) ||
      (reinterpret_cast<unsigned char *>(npc)[0x91] & 1))
    return false;
  CallMethod<getName, void *, CWideString *>(component, result);
  return true;
}

bool CodeMatches() {
  void *call = nullptr;
  Memory::ReadCall(setNameCall, call);
  return call == reinterpret_cast<void *>(setNameDisplay) &&
         Memory::MemEquals(setTargeted, {0x83, 0xEC, 0x10, 0x55, 0x56, 0x8B, 0xE9, 0x8B, 0x0D}) &&
         Memory::MemEquals(getName, {0x83, 0xEC, 0x10, 0x56, 0x57, 0x8D, 0x44, 0x24, 0x08, 0x50, 0x8B, 0xF1, 0xE8}) &&
         Memory::MemEquals(setNameDisplay, {0x8B, 0x89, 0x48, 0x02, 0x00, 0x00, 0xE9});
}

} // namespace

bool Install() {
  static bool tried = false;
  if (tried)
    return installed;
  tried = true;
  if (!CodeMatches()) {
    LogWarning("NPC name code does not match this Fable.exe, the names stay");
    return false;
  }
  installed = InstallHook("NPC target", reinterpret_cast<void *>(setTargeted), reinterpret_cast<void *>(&SetTargeted),
                          reinterpret_cast<void **>(&originalSetTargeted));
  if (installed)
    Memory::VP::InjectHook(setNameCall, SetNameOf);
  return installed;
}

bool Supported() { return installed; }

void Update() {
  if (!installed || !refresh.exchange(false))
    return;
  CThing *npc = targeted ? **targeted : nullptr;
  void *gui = *reinterpret_cast<void **>(playerGui);
  if (!npc || !gui)
    return;
  // the name over the one the hero points at changes at once
  std::string name;
  CWideString shown;
  if (Decide(npc, name) == NpcNameRule::Show::Game) {
    if (!GameName(npc, &shown))
      return;
    setName(gui, 0, &shown);
    return;
  }
  Make(&shown, name);
  setName(gui, 0, &shown);
}

void Refresh() { refresh = true; }

bool GroupHides(CThing *npc) {
  std::string name;
  return NpcGroups::Name(Uid(npc), npc->GetDefIndex(), name) == NpcNameRule::Show::Hidden;
}

bool Hidden(CThing *npc) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  const NpcNameRule::Entry *entry = NpcNameRule::Find(table, Uid(npc), npc->GetDefIndex());
  return entry && entry->hidden;
}

std::string Own(CThing *npc) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  const NpcNameRule::Entry *entry = NpcNameRule::Find(table, Uid(npc), npc->GetDefIndex());
  return entry ? entry->name : "";
}

void Set(CThing *npc, bool hidden, const std::string &name) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  NpcNameRule::Set(table, Uid(npc), npc->GetDefIndex(), hidden, name);
  Save();
}

void Reset(CThing *npc) { Set(npc, false, ""); }

bool Changed(CThing *npc) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  return NpcNameRule::Find(table, Uid(npc), npc->GetDefIndex()) != nullptr;
}

bool HideAll() {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  return table.hideAll;
}

void SetHideAll(bool hide) {
  std::lock_guard<std::mutex> lock(mutex);
  Load();
  table.hideAll = hide;
  Save();
}

} // namespace NpcNames
