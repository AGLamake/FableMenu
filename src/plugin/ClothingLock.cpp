#include "ClothingLock.h"

#include "GiveAllItems.h"
#include "RemovableRule.h"
#include "WornHideRule.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include "../minhook/include/MinHook.h"
#include "../utils/IniReader.h"
#include "../utils/ModPaths.h"
#include <mutex>
#include <unordered_map>

namespace ClothingLock {

namespace {

// the steps of AddAppearanceModifierWithReplace to the definition of a piece:
// the definition manager of a component, the definition, its appearance part
constexpr uintptr_t addModifier = 0x706950;
constexpr uintptr_t definitionManager = 0x6869d0;
constexpr uintptr_t getDefinition = 0x42b040;
constexpr uintptr_t getAppearanceDef = 0x57ff92;

// CAppearanceModifierDef::IsRemoveable
constexpr int isRemovable = 0x44;
// the global index a loaded definition keeps
constexpr int definitionIndex = 0x20;

// the worn list of CTCHeroAttachableAppearanceModifiers
constexpr int modifierLists = 0x30;
constexpr int listSize = 12;

struct Piece {
  int def;
  bool gameRemovable;
};

std::mutex lock;
// by the index in giveItems; filled once
std::unordered_map<int, Piece> pieces;
std::unordered_map<int, int> itemOfDef;
RemovableRule::Choices choices;
std::vector<int> worn[WornHideRule::partCount + 1];
bool ready = false;

// What the game is to read, by definition index: only the pieces the player has
// ever chosen something for. The hook takes this lock alone.
std::mutex chosenLock;
std::unordered_map<int, unsigned char> chosen;

using GetAppearanceDefFn = bool(__thiscall *)(void *, void **);
GetAppearanceDefFn originalAppearanceDef = nullptr;

int PartOfKind(GiveKind kind) {
  switch (kind) {
  case kindHead: return WornHideRule::head;
  case kindTorso: return WornHideRule::torso;
  case kindHands: return WornHideRule::hands;
  case kindLegs: return WornHideRule::legs;
  case kindFeet: return WornHideRule::feet;
  default: return WornHideRule::none;
  }
}

// the game counts the references itself
void Release(void *def) {
  if (def && --static_cast<int *>(def)[1] == 0) {
    using ReleaseFn = void(__thiscall *)(void *);
    reinterpret_cast<ReleaseFn>((*static_cast<void ***>(def))[1])(def);
  }
}

// Every reader of the flag gets the definition here, and the game loads it
// anew now and then, so the choice is put in as it is handed out.
bool __fastcall HookAppearanceDef(void *definition, void *, void **appearance) {
  if (!originalAppearanceDef(definition, appearance) || !*appearance)
    return false;
  std::lock_guard<std::mutex> guard(chosenLock);
  const auto found = chosen.find(*reinterpret_cast<int *>(static_cast<unsigned char *>(definition) + definitionIndex));
  if (found != chosen.end()) {
    unsigned char &flag = static_cast<unsigned char *>(*appearance)[isRemovable];
    // anything else is not the flag
    if (flag <= 1 && flag != found->second) {
      LogInfo("Definition %d is read as %sremovable", found->first, found->second ? "" : "not ");
      flag = found->second;
    }
  }
  return true;
}

bool Install() {
  if (originalAppearanceDef)
    return true;
  auto *entry = reinterpret_cast<void *>(getAppearanceDef);
  if (MH_CreateHook(entry, reinterpret_cast<void *>(&HookAppearanceDef),
                    reinterpret_cast<void **>(&originalAppearanceDef)) != MH_OK)
    return false;
  if (MH_EnableHook(entry) == MH_OK)
    return true;
  MH_RemoveHook(entry);
  originalAppearanceDef = nullptr;
  return false;
}

// what the game has for a piece nothing is chosen for yet
bool ReadRemovable(void *component, int def, bool &removable) {
  void *manager = CallMethodAndReturn<void *, definitionManager, void *>(component);
  void *outer = nullptr;
  void *inner = nullptr;
  bool found = false;
  if (manager &&
      CallMethodAndReturn<bool, getDefinition, void *, int, void **>(manager, def, &outer) && outer &&
      CallMethodAndReturn<bool, getAppearanceDef, void *, void **>(outer, &inner) && inner) {
    const unsigned char flag = static_cast<unsigned char *>(inner)[isRemovable];
    found = flag <= 1;
    removable = flag == 1;
  }
  Release(inner);
  Release(outer);
  return found;
}

void Load() {
  CIniReader user((char *)MOD_USER_INI);
  choices.locked = FavoriteList::Parse(user.ReadString("Unremovable", "locked", ""));
  choices.free = FavoriteList::Parse(user.ReadString("Unremovable", "free", ""));
}

void Save() {
  CIniReader user((char *)MOD_USER_INI);
  user.WriteString("Unremovable", "locked", FavoriteList::Join(choices.locked).c_str());
  user.WriteString("Unremovable", "free", FavoriteList::Join(choices.free).c_str());
}

bool Removable(int item, const Piece &piece) {
  return RemovableRule::Removable(choices, giveItems[item].name, piece.gameRemovable);
}

void Choose(int item, const Piece &piece) {
  std::lock_guard<std::mutex> guard(chosenLock);
  chosen[piece.def] = Removable(item, piece) ? 1 : 0;
}

void BuildTable(void *component) {
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!defs)
    return;
  for (int i = 0; i < IM_ARRAYSIZE(giveItems); ++i) {
    if (!PartOfKind(giveItems[i].kind))
      continue;
    CCharString name((char *)giveItems[i].name);
    const int def = defs->GetDefGlobalIndexFromName(&name);
    bool removable = false;
    if (def <= 0 || !ReadRemovable(component, def, removable))
      continue;
    pieces[i] = {def, removable};
    itemOfDef[def] = i;
  }
  Load();
  for (const auto &piece : pieces)
    if (FavoriteList::Has(choices.locked, giveItems[piece.first].name) ||
        FavoriteList::Has(choices.free, giveItems[piece.first].name))
      Choose(piece.first, piece.second);
  ready = !pieces.empty();
  LogInfo("Clothing to lock: %d definitions", static_cast<int>(pieces.size()));
}

void ReadWorn(void *component) {
  auto *bytes = static_cast<unsigned char *>(component);
  auto *lists = *reinterpret_cast<unsigned char **>(bytes + modifierLists);
  auto *end = *reinterpret_cast<unsigned char **>(bytes + modifierLists + 4);
  if (!lists || end - lists < listSize * (WornHideRule::clothesList + 1))
    return;
  auto *entries = lists + listSize * WornHideRule::clothesList;
  auto *first = *reinterpret_cast<WornHideRule::Entry **>(entries);
  auto *last = *reinterpret_cast<WornHideRule::Entry **>(entries + 4);
  if (!first || last < first || last - first > WornHideRule::maxEntries)
    return;
  for (auto *entry = first; entry != last; ++entry) {
    const auto found = itemOfDef.find(entry->def);
    if (found != itemOfDef.end())
      worn[PartOfKind(giveItems[found->second].kind)].push_back(found->second);
  }
}

void SetPiece(int item, bool locked) {
  const auto found = pieces.find(item);
  if (found == pieces.end())
    return;
  RemovableRule::Set(choices, giveItems[item].name, locked, found->second.gameRemovable);
  Choose(item, found->second);
}

bool CodeMatches() {
  static const bool matches =
      Memory::MemEquals(addModifier, {0x83, 0xEC, 0x10, 0x53, 0x55, 0x8B, 0x6C, 0x24}) &&
      Memory::MemEquals(definitionManager, {0x8B, 0x49, 0x04, 0xE9, 0xB8, 0x0F, 0xE4, 0xFF}) &&
      Memory::MemEquals(getDefinition, {0x55, 0x8B, 0xEC, 0x83, 0x7D, 0x08, 0x00, 0x7E}) &&
      Memory::MemEquals(getAppearanceDef, {0x55, 0x8B, 0xEC, 0x51, 0x56, 0x57, 0x6A, 0xFF});
  return matches;
}

} // namespace

bool Available() {
  std::lock_guard<std::mutex> guard(lock);
  return ready;
}

bool Clothing(int item) {
  std::lock_guard<std::mutex> guard(lock);
  return pieces.count(item) != 0;
}

bool Locked(int item) {
  std::lock_guard<std::mutex> guard(lock);
  const auto found = pieces.find(item);
  return found != pieces.end() && !Removable(item, found->second);
}

void SetLocked(int item, bool locked) {
  std::lock_guard<std::mutex> guard(lock);
  SetPiece(item, locked);
  Save();
}

bool Worn(int part) {
  std::lock_guard<std::mutex> guard(lock);
  return WornHideRule::Bit(part) && !worn[part].empty();
}

int WornItem(int part) {
  std::lock_guard<std::mutex> guard(lock);
  return WornHideRule::Bit(part) && !worn[part].empty() ? worn[part].front() : -1;
}

bool PartLocked(int part) {
  std::lock_guard<std::mutex> guard(lock);
  if (!WornHideRule::Bit(part) || worn[part].empty())
    return false;
  for (int item : worn[part])
    if (Removable(item, pieces[item]))
      return false;
  return true;
}

void SetPartLocked(int part, bool locked) {
  std::lock_guard<std::mutex> guard(lock);
  if (!WornHideRule::Bit(part))
    return;
  for (int item : worn[part])
    SetPiece(item, locked);
  Save();
}

void Update(CThing *hero, bool loading) {
  std::lock_guard<std::mutex> guard(lock);
  for (auto &part : worn)
    part.clear();
  if (loading || !hero)
    return;
  if (!CodeMatches() || !hero->HasTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS))
    return;
  void *component = hero->GetTC(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS);
  if (!component)
    return;
  if (!ready)
    BuildTable(component);
  bool wanted = false;
  {
    std::lock_guard<std::mutex> inner(chosenLock);
    wanted = !chosen.empty();
  }
  static bool failed = false;
  if (wanted && !failed && !Install()) {
    failed = true;
    LogError("Unable to hook the appearance definitions, clothing stays as the game has it");
  }
  ReadWorn(component);
}

} // namespace ClothingLock
