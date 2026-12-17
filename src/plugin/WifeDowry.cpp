#include "WifeDowry.h"
#include "InputLimits.h"
#include "../core.h"
#include "../fable/FCore.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../helper/InstallHook.h"
#include "../utils/IniReader.h"
#include "../utils/MemoryMgr.h"
#include "../utils/ModPaths.h"
#include <map>
#include <mutex>

namespace {

const char section[] = "Dowry";

// CDefClassBase::GetSubDef<CWifeDef>, the game reads the dowry only through it
typedef bool(__fastcall *GetWifeDefType)(void *thingDef, void *, void **wifeDef);
GetWifeDefType originalGetWifeDef;

// CTCWife::InitWifeAtEndOfMarriageFrescoEndFadeIn pays the dowry,
// CTCWife::GlobalUpdate tells the sum on the screen
typedef void(__thiscall *WeddingEndType)(void *wife);
typedef void(__thiscall *WifeGlobalUpdateType)(void *wife, bool);
WeddingEndType originalWeddingEnd;
WifeGlobalUpdateType originalGlobalUpdate;

// whom the game reads the dowry for, inside the two above
thread_local CThing *spouse;

struct SpouseScope {
  CThing *previous = spouse;
  explicit SpouseScope(void *wife) { spouse = *reinterpret_cast<CThing **>(static_cast<char *>(wife) + 4); }
  ~SpouseScope() { spouse = previous; }
};

std::mutex mutex;
// the sums of the game, by group number
std::map<int, int> originals;
// what has been read from the ini, -1 for no change
std::map<std::string, std::string> changes;

const std::string &Read(const std::string &key) {
  const auto found = changes.find(key);
  if (found != changes.end())
    return found->second;
  CIniReader user((char *)MOD_USER_INI);
  return changes[key] = user.ReadString(section, key.c_str(), "");
}

void Write(const std::string &key, const std::string &value) {
  changes[key] = value;
  CIniReader user((char *)MOD_USER_INI);
  user.WriteString(section, key.c_str(), value.c_str());
}

// the sum of a whole group, its change if there is one
int Shared(int number, int original) {
  const int change = WifeDowryRule::Parse(Read(WifeDowryRule::Key(number, original)), InputLimits::maxGold);
  return change < 0 ? original : change;
}

int OtherShared(int number) { return Shared(number, WifeDowryRule::GameSum(number)); }

uint64_t Uid(CThing *thing) {
  // without the hooks a sum of one character would never be paid
  if (!thing || !originalWeddingEnd || !originalGlobalUpdate)
    return 0;
  return *reinterpret_cast<const uint64_t *>(reinterpret_cast<const char *>(thing) + 0x18);
}

// puts into the definition what this character is to get, the sum of the group
// with no character, and tells what was there
WifeDowry::Group Apply(void *thingDef, void *wifeDef, CThing *thing) {
  CCharString name((char *)"CWifeDef");
  // the same virtual call the game finds this definition with
  typedef int *(__thiscall * SubDefType)(void *, CCharString *);
  const int number = *reinterpret_cast<SubDefType>((*reinterpret_cast<void ***>(thingDef))[0x38 / 4])(thingDef, &name);
  int *sum = reinterpret_cast<int *>(static_cast<char *>(wifeDef) + 0x28);

  std::lock_guard<std::mutex> lock(mutex);
  const int original = originals.emplace(number, *sum).first->second;
  WifeDowry::Group group = {number, original, Shared(number, original), Uid(thing), {WifeDowryRule::Choice::None, 0}};
  if (group.uid)
    group.own = WifeDowryRule::ParseChoice(Read(WifeDowryRule::SpouseKey(group.uid, number, original)),
                                           InputLimits::maxGold);
  *sum = WifeDowryRule::Paid(group.sum, group.own, OtherShared);
  return group;
}

bool __fastcall GetWifeDef(void *thingDef, void *edx, void **wifeDef) {
  const bool found = originalGetWifeDef(thingDef, edx, wifeDef);
  if (found && *wifeDef)
    Apply(thingDef, *wifeDef, spouse);
  return found;
}

void __fastcall WeddingEnd(void *wife, void *) {
  SpouseScope scope(wife);
  originalWeddingEnd(wife);
}

void __fastcall GlobalUpdate(void *wife, void *, bool flag) {
  SpouseScope scope(wife);
  originalGlobalUpdate(wife, flag);
}

bool Supported() {
  static const bool matches =
      Memory::MemEquals(0x6D3DC0, {0x51, 0x56, 0x57, 0x6A, 0xFF, 0x8B, 0xF1, 0x68, 0x68, 0x41, 0x24, 0x01});
  return matches;
}

// both, or a character would be told one sum and paid another
void InstallSpouseHooks() {
  if (!Memory::MemEquals(0x6CF480, {0x51, 0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04, 0x8B, 0x48, 0x70}) ||
      !Memory::MemEquals(0x6D0830, {0x83, 0xEC, 0x28, 0x56, 0x8B, 0xF1, 0x8A, 0x46, 0x29})) {
    LogWarning("Wife code does not match this Fable.exe, dowry only by groups");
    return;
  }
  InstallHook("WeddingEnd", reinterpret_cast<void *>(0x6CF480), reinterpret_cast<void *>(&WeddingEnd),
              reinterpret_cast<void **>(&originalWeddingEnd));
  InstallHook("WifeGlobalUpdate", reinterpret_cast<void *>(0x6D0830), reinterpret_cast<void *>(&GlobalUpdate),
              reinterpret_cast<void **>(&originalGlobalUpdate));
}

} // namespace

void WifeDowry::Install() {
  static bool tried = false;
  if (tried || !Supported())
    return;
  tried = true;
  InstallHook("WifeDowry", reinterpret_cast<void *>(0x6D3DC0), reinterpret_cast<void *>(&GetWifeDef),
              reinterpret_cast<void **>(&originalGetWifeDef));
  InstallSpouseHooks();
}

bool WifeDowry::Find(CThing *creature, Group &group) {
  if (!originalGetWifeDef)
    return false;
  void *thingDef = *reinterpret_cast<void **>(reinterpret_cast<char *>(creature) + 0x70);
  void *wifeDef = nullptr;
  if (!thingDef)
    return false;
  const bool found = originalGetWifeDef(thingDef, nullptr, &wifeDef) && wifeDef;
  if (found)
    group = Apply(thingDef, wifeDef, creature);
  if (wifeDef && --reinterpret_cast<int *>(wifeDef)[1] == 0)
    reinterpret_cast<void(__thiscall *)(void *)>((*reinterpret_cast<void ***>(wifeDef))[1])(wifeDef);
  return found;
}

void WifeDowry::Set(const Group &group, int sum) {
  std::lock_guard<std::mutex> lock(mutex);
  Write(WifeDowryRule::Key(group.number, group.original), sum < 0 ? "" : std::to_string(sum));
}

void WifeDowry::SetOwn(const Group &group, const WifeDowryRule::Choice &choice) {
  if (!group.uid)
    return;
  std::lock_guard<std::mutex> lock(mutex);
  Write(WifeDowryRule::SpouseKey(group.uid, group.number, group.original), WifeDowryRule::Format(choice));
}

int WifeDowry::GroupSum(int number) {
  std::lock_guard<std::mutex> lock(mutex);
  return OtherShared(number);
}
