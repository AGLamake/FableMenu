#include "ChestKeys.h"
#include "../core.h"
#include "../fable/Thing.h"
#include "../helper/InstallHook.h"
#include "../utils/IniReader.h"
#include "../utils/MemoryMgr.h"
#include "../utils/ModPaths.h"
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>

namespace {

const char section[] = "ChestKeys";

typedef int(__fastcall *GetNumberType)(void *chest, void *, void *keyName);
typedef void(__fastcall *ShowMessageType)(void *chest, void *);
GetNumberType originalGetNumber;
ShowMessageType originalShowMessage;

std::mutex mutex;
// what has been read from the ini, -1 for no change
std::map<std::string, int> changes;

std::string OwnKey(const CThing *chest) {
  unsigned long long uid;
  memcpy(&uid, reinterpret_cast<const char *>(chest) + 0x18, sizeof(uid));
  return "chest." + std::to_string(uid);
}

std::string KindKey(CThing *chest) {
  const CDefString name = chest->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, name.tablePos);
  const char *internal = buffer.unk ? buffer.GetStringData() : nullptr;
  return internal ? std::string("kind.") + internal : std::string();
}

int Change(const std::string &key) {
  if (key.empty())
    return -1;
  std::lock_guard<std::mutex> lock(mutex);
  const auto found = changes.find(key);
  if (found != changes.end())
    return found->second;
  CIniReader user((char *)MOD_USER_INI);
  const std::string value = user.ReadString(section, key.c_str(), "");
  return changes[key] = value.empty() ? -1 : atoi(value.c_str());
}

void Keep(const std::string &key, int count) {
  if (key.empty())
    return;
  std::lock_guard<std::mutex> lock(mutex);
  changes[key] = count;
  CIniReader user((char *)MOD_USER_INI);
  user.WriteString(section, key.c_str(), count < 0 ? "" : std::to_string(count).c_str());
}

// the number in the definition of this chest while the object lives, null if
// the chest is not locked by keys
class Required {
public:
  explicit Required(CThing *chest) {
    void *def = *reinterpret_cast<void **>(reinterpret_cast<char *>(chest) + 0x70);
    if (!def || !CallMethodAndReturn<bool, 0x74F7D0, void *, void **>(def, &counted) || !counted)
      return;
    // the key item and how many of it
    char *data = static_cast<char *>(counted);
    int *keys = reinterpret_cast<int *>(data + 0x38);
    if (*reinterpret_cast<int *>(data + 0x34) > 0 && *keys > 0)
      count = keys;
  }
  ~Required() {
    if (counted && --reinterpret_cast<int *>(counted)[1] == 0)
      reinterpret_cast<void(__thiscall *)(void *)>((*reinterpret_cast<void ***>(counted))[1])(counted);
  }
  int *count = nullptr;

private:
  void *counted = nullptr;
};

// runs the game's code with the changed number in the definition
template <class Call> void WithChange(void *component, Call call) {
  CThing *chest = *reinterpret_cast<CThing **>(static_cast<char *>(component) + 4);
  int change = chest ? Change(OwnKey(chest)) : -1;
  if (chest && change < 0)
    change = Change(KindKey(chest));
  if (change < 0) {
    call();
    return;
  }
  Required required(chest);
  if (!required.count) {
    call();
    return;
  }
  const int original = *required.count;
  *required.count = change;
  call();
  *required.count = original;
}

int __fastcall GetNumber(void *chest, void *edx, void *keyName) {
  int result = 0;
  WithChange(chest, [&] { result = originalGetNumber(chest, edx, keyName); });
  return result;
}

void __fastcall ShowMessage(void *chest, void *edx) {
  WithChange(chest, [&] { originalShowMessage(chest, edx); });
}

bool Supported() {
  static const bool matches =
      Memory::MemEquals(0x750050, {0x83, 0xEC, 0x08, 0x56, 0x57, 0x8B, 0xF9}) &&
      Memory::MemEquals(0x750110, {0x83, 0xEC, 0x0C, 0x56, 0x57, 0x8B, 0xF9}) &&
      Memory::MemEquals(0x74F7D0, {0x51, 0x56, 0x57, 0x6A, 0xFF, 0x8B, 0xF1});
  return matches;
}

} // namespace

void ChestKeys::Install() {
  static bool tried = false;
  if (tried || !Supported())
    return;
  tried = true;
  InstallHook("ChestKeys", reinterpret_cast<void *>(0x750050), reinterpret_cast<void *>(&GetNumber),
              reinterpret_cast<void **>(&originalGetNumber));
  InstallHook("ChestMessage", reinterpret_cast<void *>(0x750110), reinterpret_cast<void *>(&ShowMessage),
              reinterpret_cast<void **>(&originalShowMessage));
}

int ChestKeys::Original(CThing *chest) {
  if (!Supported())
    return 0;
  Required required(chest);
  return required.count ? *required.count : 0;
}

int ChestKeys::OfKind(CThing *chest) { return Change(KindKey(chest)); }
int ChestKeys::Own(CThing *chest) { return Change(OwnKey(chest)); }
void ChestKeys::SetKind(CThing *chest, int count) { Keep(KindKey(chest), count); }
void ChestKeys::SetOwn(CThing *chest, int count) { Keep(OwnKey(chest), count); }
