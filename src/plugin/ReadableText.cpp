#include "ReadableText.h"
#include <map>
#include "Placement.h"
#include "PlacementList.h"
#include "menu/MenuCommon.h"

namespace ReadableText {
namespace {

// CTCActionUseReadable: every action on use sits under the same id
const unsigned int readableVTable = 0x123F234;

struct OwnText {
  std::string text;
  std::string original;
};
// by uid, also for things the layout does not keep
std::map<uint64_t, OwnText> ownTexts;

unsigned char *Component(CThing *thing) {
  if (!thing || !thing->HasTC(TCI_ON_ACTION_USE))
    return nullptr;
  auto *component = reinterpret_cast<unsigned char *>(thing->GetTC(TCI_ON_ACTION_USE));
  return component && *reinterpret_cast<unsigned int *>(component) == readableVTable ? component : nullptr;
}

uint64_t Uid(CThing *thing) { return *reinterpret_cast<const uint64_t *>(reinterpret_cast<const char *>(thing) + 0x18); }

std::string ToUTF8(const wchar_t *text) {
  if (!text)
    return "";
  const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
  if (size <= 1)
    return "";
  std::string result(size, 0);
  WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], size, NULL, NULL);
  result.resize(size - 1);
  return result;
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

} // namespace

bool Is(CThing *thing) { return Component(thing) != nullptr; }

std::string Tag(CThing *thing) {
  unsigned char *component = Component(thing);
  return component ? ToUTF8(reinterpret_cast<CWideString *>(component + 0x18)->GetWideStringData()) : "";
}

std::string Shown(const std::string &tag) {
  // names of game texts are plain ASCII
  for (unsigned char c : tag)
    if (c <= ' ' || c > '~')
      return tag;
  auto *game = reinterpret_cast<unsigned char *>(CMainGameComponent::Get());
  void *bank = game ? *reinterpret_cast<void **>(game + 0x14) : nullptr;
  if (!bank || tag.empty())
    return tag;
  CCharString name((char *)tag.c_str());
  CWideString text;
  // NGameText::CDataBank, empty if there is no such text
  CallMethodAndReturn<CWideString *, 0x9C95E0, void *, CWideString *, CCharString *>(bank, &text, &name);
  const std::string found = ToUTF8(text.GetWideStringData());
  return found.empty() ? tag : found;
}

bool ReadByQuest(CThing *thing) {
  unsigned char *component = Component(thing);
  const unsigned char *def = component ? *reinterpret_cast<unsigned char **>(component + 0x14) : nullptr;
  return def && def[0x25];
}

bool Write(CThing *thing, const std::string &tag) {
  unsigned char *component = Component(thing);
  if (!component)
    return false;
  const std::wstring wide = ToWide(tag);
  CWideString value;
  // the game's own constructor and assignment
  CallMethod<0x99B6B0, CWideString *, const wchar_t *>(&value, wide.c_str());
  CallMethod<0x99B7D0, unsigned char *, CWideString *>(component + 0x18, &value);
  return true;
}

bool Original(CThing *thing, std::string &tag) {
  if (Placement::OriginalText(thing, tag))
    return true;
  // another savegame may give the uid to another thing
  const auto found = ownTexts.find(Uid(thing));
  if (found == ownTexts.end() || found->second.text != Tag(thing))
    return false;
  tag = found->second.original;
  return true;
}

void Set(CThing *thing, const std::string &text) {
  const std::string line = PlacementList::OneLine(text);
  if (line.empty())
    return;
  std::string original;
  if (!Original(thing, original))
    original = Tag(thing);
  if (!Write(thing, line))
    return;
  ownTexts[Uid(thing)] = {line, original};
  Placement::TextSet(thing, line, original);
}

void Restore(CThing *thing) {
  std::string original;
  if (!Original(thing, original) || !Write(thing, original))
    return;
  ownTexts.erase(Uid(thing));
  Placement::TextReset(thing);
}

} // namespace ReadableText
