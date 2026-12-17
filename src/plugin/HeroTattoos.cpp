#include "HeroTattoos.h"

#include "../fable/GameDefinitionManager.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <mutex>

namespace HeroTattoos {

// English titles from the game texts. Custom cards are left out: they need
// an image in the player's folder.
const Card cards[] = {
    {"OBJECT_TATTOO_CARD_CHEST_01", "Dark Vortex Tattoo"},
    {"OBJECT_TATTOO_CARD_CHEST_02", "Balverine Skull Tattoo"},
    {"OBJECT_TATTOO_CARD_CHEST_03", "Karlan Wings Tattoo"},
    {"OBJECT_TATTOO_CARD_CHEST_04", "Gryphon Tattoo"},
    {"OBJECT_TATTOO_CARD_BACK_01", "Firis Head Tattoo"},
    {"OBJECT_TATTOO_CARD_BACK_02", "Deathlicon Tattoo"},
    {"OBJECT_TATTOO_CARD_BACK_03", "Harion Shoulder Tattoo"},
    {"OBJECT_TATTOO_CARD_ARMS_01", "Tallin Clan Arm Tattoo"},
    {"OBJECT_TATTOO_CARD_ARMS_02", "Seachaos Arm Tattoo"},
    {"OBJECT_TATTOO_CARD_ARMS_03", "Harion Arm Tattoo"},
    {"OBJECT_TATTOO_CARD_LEGS_01", "Tallin Clan Leg Tattoo"},
    {"OBJECT_TATTOO_CARD_LEGS_02", "Seachaos Leg Tattoo"},
    {"OBJECT_TATTOO_CARD_FACE_01", "Spiral Dementia Tattoo"},
    {"OBJECT_TATTOO_CARD_FACE_02", "Autumn Leaves Tattoo"},
    {"OBJECT_TATTOO_CARD_FACE_03", "Somrune Tattoo"},
    {"OBJECT_TATTOO_CARD_BS_BACK_01", "Fire Monkey Tattoo"},
    {"OBJECT_TATTOO_CARD_BS_BACK_02", "Harvest Tattoo"},
    {"OBJECT_TATTOO_CARD_BS_BACK_03", "Golden Harvest Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_ARMS_01", "Vambrace Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_BACK_01", "The Eyes of Avo Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_BACK_02", "The Eyes of Skorm Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_BACK_03", "Four Spades Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_BACK_04", "Coron Night Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_BACK_05", "Coron Dawn Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_BACK_06", "Coron Dusk Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_FACE_01", "Arrowhead Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_FACE_02", "Coron Mask Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_FACE_03", "Seacorpse Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_FACE_04", "Coron Visor Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_FACE_05", "Doublearrow Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_FACE_06", "Arrow Tongue Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_TORSO_01", "Coron Birth Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_TORSO_02", "Ruon Peak Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_TORSO_03", "Froydian Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_TORSO_04", "Kryndon Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_TORSO_05", "Lopion Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_TORSO_06", "Coron Wave Tattoo"},
    {"OBJECT_TATTOO_CARD_HC_TORSO_07", "Valiance Tattoo"},
    {"OBJECT_TATTOO_CARD_KHG_CHEST_01", "Gryphonite Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_CHEST_01", "Furite Swirl Torso Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_CHEST_02", "Furite Deathead Torso Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_CHEST_03", "Furite Flame Stomach Tattoo"},
    {"OBJECT_TATTOO_CARD_KHG_BACK_01", "Dorgon Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_BACK_01", "Furite Swirl Back Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_BACK_02", "Furite Deathead Back Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_BACK_03", "Furite Flame Back Tattoo"},
    {"OBJECT_TATTOO_CARD_KHG_ARMS_01", "Red Widow Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_ARMS_01", "Furite Arm Tattoo"},
    {"OBJECT_TATTOO_CARD_KHG_LEGS_01", "Poison Web Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_LEGS_01", "Furite War Leg Tattoo"},
    {"OBJECT_TATTOO_CARD_KHG_FACE_01", "Howl Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_FACE_01", "Furite Stripe Face Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_FACE_02", "Furite Funeral Face Tattoo"},
    {"OBJECT_TATTOO_CARD_KHGWAR_FACE_03", "Furite Flash Face Tattoo"},
    {"OBJECT_TATTOO_CARD_CHEST_BBB", "Big Blue Box Chest Tattoo"},
    {"OBJECT_TATTOO_CARD_BACK_BBB", "Big Blue Box Back Tattoo"},
    {"OBJECT_TATTOO_CARD_CHEST_LH", "Lionhead Chest Tattoo"},
    {"OBJECT_TATTOO_CARD_BACK_LH", "Lionhead Back Tattoo"},
    {"OBJECT_TATTOO_CARD_BACK_BALVERINE", "Balverine Tattoo"},
    {"OBJECT_TATTOO_CARD_BACK_DRAGON", "Dragon Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_01", "Snowspire Slinger Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_02", "Snowspire Commander Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_03", "Snowspire Swordsman Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_04", "Snowspire Spearman Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_05", "Snowspire Axeman Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_06", "Snowspire Archer Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_07", "Snowspire Crossbowman Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_08", "Snowspire General Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_BLACKSMITH", "Snowspire Blacksmith Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_GUARD", "Snowspire Guard Tattoo"},
    {"OBJECT_TATTOO_CARD_SS_FACE_INNKEEPER", "Snowspire Innkeeper Tattoo"},
};
const int numCards = sizeof(cards) / sizeof(cards[0]);

namespace {

enum class Action { None, Add, Remove, RemoveAll };

struct Request {
  Action action = Action::None;
  int card = -1;
};

std::mutex stateMutex;
Request pending;
State shown;

// touched only from the world update
int defIndex[sizeof(cards) / sizeof(cards[0])];
bool cardsResolved = false;

bool CodeMatches() {
  // AddTattoo(long), RemoveAllTattoos and the definition table read in
  // CDefinitionManager::GetPDefFromGlobalIndex
  static const bool matches =
      Memory::MemEquals(0x71DA70, {0x83, 0xec, 0x08, 0x53, 0x56, 0x57, 0x8b, 0xf1}) &&
      Memory::MemEquals(0x71CE30, {0x51, 0x56, 0x57, 0x8b, 0xf1, 0x8b, 0x4e, 0x20}) &&
      Memory::MemEquals(0x9AD9EE, {0x8b, 0x86, 0xa4, 0x00, 0x00, 0x00,
                                   0x8b, 0x0c, 0xb8, 0x8b, 0x49, 0x0c});
  static bool logged = false;
  if (!matches && !logged) {
    LogWarning("Tattoo code does not match this Fable.exe, tattoos are disabled");
    logged = true;
  }
  return matches;
}

void ResolveCards(CGameDefinitionManager *defs) {
  if (cardsResolved)
    return;
  for (int i = 0; i < numCards; ++i) {
    CCharString name(const_cast<char *>(cards[i].object));
    defIndex[i] = defs->GetDefGlobalIndexFromName(&name);
    if (defIndex[i] <= 0)
      LogWarning("Tattoo card %s not found", cards[i].object);
  }
  cardsResolved = true;
}

// The hero keeps tattoos as pointers to the card definitions, so compare them
// with what the definition table holds for each card. A card that isn't loaded
// has no pointer there and can't be on the hero either.
const void *LoadedDef(CGameDefinitionManager *defs, int index) {
  // the table is a vector: begin at 0xa4, end at 0xa8
  auto *bytes = reinterpret_cast<unsigned char *>(defs);
  auto *table = *reinterpret_cast<unsigned char ***>(bytes + 0xa4);
  auto *end = *reinterpret_cast<unsigned char ***>(bytes + 0xa8);
  if (!table || end < table || index < 0 || index >= end - table)
    return nullptr;
  unsigned char *entry = table[index];
  return entry ? *reinterpret_cast<const void **>(entry + 0xc) : nullptr;
}

bool ReadWorn(CTCHeroMorph *morph, CGameDefinitionManager *defs, std::vector<int> &worn,
              int &unknown) {
  const auto begin = morph->m_pTattoosBegin;
  const auto end = morph->m_pTattoosEnd;
  if (end < begin || end - begin > 64 || (!begin && end))
    return false;
  for (auto it = begin; it != end; ++it) {
    int found = -1;
    for (int i = 0; i < numCards && found < 0; ++i) {
      if (defIndex[i] > 0 && *it == LoadedDef(defs, defIndex[i]))
        found = i;
    }
    if (found < 0)
      ++unknown;
    else
      worn.push_back(found);
  }
  return true;
}

bool IsLive(CThing *thing) {
  return thing && !(reinterpret_cast<unsigned char *>(thing)[0x91] & 1);
}

void Apply(CTCHeroMorph *morph, CGameDefinitionManager *defs, const Request &request) {
  switch (request.action) {
  case Action::Add:
    if (defIndex[request.card] > 0) {
      morph->AddTatoo(defIndex[request.card]);
      LogInfo("Hero tattoo %s added", cards[request.card].object);
    }
    break;
  case Action::RemoveAll:
    morph->RemoveAllTatoos();
    LogInfo("Hero tattoos removed");
    break;
  case Action::Remove: {
    // The game can only remove all tattoos at once, so put the others back
    std::vector<int> worn;
    int unknown = 0;
    if (!ReadWorn(morph, defs, worn, unknown) || unknown)
      break;
    bool found = false;
    for (int card : worn)
      found |= card == request.card;
    if (!found)
      break;
    morph->RemoveAllTatoos();
    for (int card : worn) {
      if (card != request.card)
        morph->AddTatoo(defIndex[card]);
    }
    LogInfo("Hero tattoo %s removed", cards[request.card].object);
    break;
  }
  default:
    break;
  }
}

bool Queue(Action action, int card) {
  std::lock_guard<std::mutex> lock(stateMutex);
  if (!shown.available || pending.action != Action::None)
    return false;
  pending = {action, card};
  return true;
}

void Refresh(CThing *hero, const Request &request) {
  auto *defs = CGameDefinitionManager::GetDefinitionManager();
  CTCHeroMorph *morph = IsLive(hero) && defs && CodeMatches()
      ? (CTCHeroMorph *)hero->GetTC(TCI_APPEARANCE_MORPH)
      : nullptr;
  State state;
  if (morph) {
    ResolveCards(defs);
    if (request.action != Action::None)
      Apply(morph, defs, request);
    state.available = ReadWorn(morph, defs, state.worn, state.unknown);
  }

  std::lock_guard<std::mutex> lock(stateMutex);
  shown = state;
}

} // namespace

State GetState() {
  std::lock_guard<std::mutex> lock(stateMutex);
  State state = shown;
  state.busy = pending.action != Action::None;
  return state;
}

bool RequestAdd(int card) {
  return card >= 0 && card < numCards && Queue(Action::Add, card);
}

bool RequestRemove(int card) {
  return card >= 0 && card < numCards && Queue(Action::Remove, card);
}

bool RequestRemoveAll() {
  return Queue(Action::RemoveAll, -1);
}

void Update(CThing *hero, bool loading, bool menuOpen) {
  Request request;
  {
    std::lock_guard<std::mutex> lock(stateMutex);
    request = pending;
    pending = {};
    if (!hero || loading) {
      shown = {};
      return;
    }
  }
  if (!menuOpen && request.action == Action::None)
    return;

  Refresh(hero, request);
}

State Read(CThing *hero) {
  Refresh(hero, {});
  return GetState();
}

} // namespace HeroTattoos
