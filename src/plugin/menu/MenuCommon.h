// Shared by Menu.cpp and the tab files in this folder
#pragma once
#include "../Menu.h"
#include "../LangStrings.h"
#include "../Settings.h"

#include "../../helper/eKeyboardMan.h"
#include "../../helper/eMouse.h"

#include "../../Fable.h"
#include "../../utils/MemoryMgr.h"

#include "../../gui/gui_impl_dx9.h"
#include "../../gui/imgui/imgui.h"
#include "../../gui/notifications.h"

#include "../FreeCamera.h"

#include <Windows.h>

#include "../../fable/Thing.h"
#include "../../fable/GameAccess.h"
#include "../../fable/DeadCreature.h"
#include "../GameTime.h"
#include "../GuardRespawn.h"
#include "../RememberedToggles.h"
#include "../CodePatches.h"
#include "../BodyModels.h"
#include "../CharacterAppearance.h"
#include "../ItemModels.h"
#include "../GiveAllItems.h"
#include "../Travel.h"
#include "../GameFlow.h"
#include "../ItemIcons.h"
#include "../WorldActions.h"
#include "../DictionaryIndex.h"
#include "../InputLimits.h"
#include "../ThingTransform.h"
#include "../../core.h"
#include "../../minhook/include/MinHook.h"
#include "../../gui/log.h"
#include "../../utils/CsvReader.h"
#include "../../utils/IniReader.h"
#include "../../utils/ModPaths.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <new>
#include <unordered_map>
#include <string>

using namespace Memory::VP;

extern std::atomic<bool> hideSheathedWeapons;
extern std::atomic<int> givePotionState;
extern std::atomic<int> givePotionGroups;
// of each entry that stacks
extern std::atomic<int> givePotionCount;
extern std::atomic<int> giveItemResults[IM_ARRAYSIZE(giveItems)];
extern std::atomic<bool> giveItemCancel;
extern std::atomic<CThing *> givePotionHero;

struct GiveStyleCard {
  const char *model;
  const char *card;
  const char *hairKey = nullptr;
  const char *hairLabel = nullptr;
};
static const GiveStyleCard giveStyleCards[] = {
    {"OBJECT_HERO_HAIR", "OBJECT_HAIRCUT_CARD_01",
     "ap_hair_default", "Default"},
    {"OBJECT_HERO_HAIR_SHORT_01", "OBJECT_HAIRCUT_CARD_SHORT",
     "ap_hair_short", "Short"},
    {"OBJECT_HERO_HAIR_PONYTAIL_01", "OBJECT_HAIRCUT_CARD_PONYTAIL",
     "ap_hair_ponytail", "Ponytail"},
    {"OBJECT_HERO_HAIR_YOUNG_01", "OBJECT_HAIRCUT_CARD_06",
     "ap_hair_young", "Young hero"},
    {"OBJECT_HERO_HAIR_MOHAWK_01", "OBJECT_HAIRCUT_CARD_07",
     "ap_hair_mohawk", "Mohawk"},
    {"OBJECT_HERO_HAIR_PLATS_01", "OBJECT_HAIRCUT_CARD_08",
     "ap_hair_plaits", "Plaits"},
    {"OBJECT_HERO_HAIR_BASIN_01", "OBJECT_HAIRCUT_CARD_MOP",
     "ap_hair_basin", "Basin"},
    {"OBJECT_HERO_HAIR_BUZZ_01", "OBJECT_HAIRCUT_CARD_SHAVED",
     "ap_hair_buzz", "Buzz cut"},
    {"OBJECT_HERO_NO_HAIR_01", "OBJECT_HAIRCUT_CARD_BALD",
     "ap_hair_bald", "Bald"},
    {"OBJECT_HERO_BEARD_01", "OBJECT_BEARD_CARD_01"},
    {"OBJECT_HERO_BEARD_02", "OBJECT_BEARD_CARD_02"},
    {"OBJECT_HERO_BEARD_03", "OBJECT_BEARD_CARD_03"},
    {"OBJECT_HERO_BEARD_MUTTON_01", "OBJECT_BEARD_CARD_04"},
    {"OBJECT_HERO_BEARD_LONG_01", "OBJECT_BEARD_CARD_05"},
    {"OBJECT_HERO_BEARD_CHIN_01", "OBJECT_BEARD_CARD_06"},
    {"OBJECT_HERO_BEARD_STRIP_01", "OBJECT_BEARD_CARD_07"},
    {"OBJECT_HERO_BEARD_TRAMP_01", "OBJECT_BEARD_CARD_08"},
    {"OBJECT_HERO_BEARD_WATSON_01", "OBJECT_BEARD_CARD_09"},
    {"OBJECT_HERO_NO_BEARD_OR_TASH", "OBJECT_BEARD_CARD_CLEAN_SHAVEN"},
    {"OBJECT_HERO_TASHTRADER_01", "OBJECT_TASH_CARD_02"},
    {"OBJECT_HERO_TASHKHG_01", "OBJECT_TASH_CARD_03"},
    {"OBJECT_HERO_TASHSHERIFF_01", "OBJECT_TASH_CARD_04"},
    {"OBJECT_HERO_TASHCHINESE_01", "OBJECT_TASH_CARD_05"},
    {"OBJECT_HERO_TASHSMALL_01", "OBJECT_TASH_CARD_06"},
    {"OBJECT_HERO_TASHSMITH_01", "OBJECT_TASH_CARD_01"},
};
bool MatchesGiveGroup(int index, int group);
void UpdateGivingItems(CWorld *wrld, CThing *hero);
void StopGivingItems();
int GiveItemByName(CThing *hero, const char *itemName, int count);
// whether it makes sense to ask how many
bool GiveCountable(int index, int defId);
void GiveListedItem(CThing *hero, int index, int count);

extern std::atomic<bool> stopLastGuardTier;

extern bool slotsLimit;
extern bool fishingAnywhere;
extern bool disableRegionBounds;
extern bool creatureDecay;

void SetSlotsLimitDisabled(bool disabled);
void SetLandFishing(bool enabled);
void SetRegionBoundsDisabled(bool disabled);
void SetCreatureDecay(bool enabled);
void SetHideAutoSave(bool hide);
extern bool keepSummonCreature;
// stops kills from changing the creature of the Summon spell
void SetKeepSummonCreature(bool keep);
extern bool rushNoTarget;
// the hero's Assassin Rush goes straight ahead, not at an enemy
void SetRushNoTarget(bool on);

// Menu toggles kept in user.ini [Toggles] while bRememberToggles is on.
// Toggles of a single creature or object are never kept.
enum eRememberedToggle {
  RT_INFINITE_HEALTH,
  RT_INFINITE_WILL,
  RT_HERO_GOD_MODE,
  RT_HERO_JUMP,
  RT_HERO_SPRINT,
  RT_NO_SLOTS_LIMIT,
  RT_LAND_FISHING,
  RT_NO_REGION_BOUNDS,
  RT_CREATURE_DECAY,
  RT_NO_BODYGUARDS_LIMIT,
  RT_HIDE_AUTOSAVE,
  RT_HIDE_SHEATHED,
  RT_STOP_LAST_GUARD_TIER,
  RT_MINIMAP,
  RT_DISPLAY_HUD,
  RT_ENEMY_GOD_MODE,
  RT_PARTICLES,
  RT_QUEST_REGIONS,
  RT_SKIP_CUTSCENES,
  RT_KEEP_SUMMON_CREATURE,
  RT_NO_ITEM_LIMIT,
  RT_RUSH_NO_TARGET,
  // the pieces the hero wears and does not show, in the order of WornHideRule::Part
  RT_HIDE_WORN_HEAD,
  RT_HIDE_WORN_TORSO,
  RT_HIDE_WORN_HANDS,
  RT_HIDE_WORN_LEGS,
  RT_HIDE_WORN_FEET,
  RT_SHIELD_THORNS,
  RT_NO_NEW_SCARS,
  RT_KEEP_HAIR,
  RT_KEEP_CLOTHES,
  RT_COUNT
};

void RememberToggle(int id, bool value);
void RememberCurrentToggles();
void ApplyToggle(int id, bool value, CWorld *wrld);
// from the world update, null outside the game
void UpdateRememberedToggles(CWorld *wrld);
void UpdateSheathedItems(CThing *hero);
// takes back the change Drop Carried makes to the game, from the world update
void UpdateDropPatch();

// English strings are the defaults in the code, so English reads no file.
// Strings are read from the game thread as well, the rest is for the menu.
class CLang {
public:
  void SetLanguage(const std::string &code);

  // The text stays where it is after a change of the language too
  const std::string &ReadString(const char *section, const char *key,
                                const char *defaultValue) {
    return m_strings.load()->Read(section, key, defaultValue);
  }

  const std::string &Code() const { return m_code; }
  const std::string &Name() const { return m_name; }

private:
  std::string m_code;
  std::string m_name;
  std::atomic<LangStrings *> m_strings{nullptr};
};

CLang &GetLang();
// the name of an HK_ hotkey
const std::string &HotkeyName(int hotkey);

// printf into a string as long as the text needs
std::string FormatText(const char *format, ...);

// Text fields: creature, object and particle names; other names of the game;
// names of files
const size_t spawnNameSize = 512;
const size_t gameNameSize = 256;
const size_t fileNameSize = 64;

void ShowHelpMarker(const char *desc);

// Greys out the widgets that follow while it is alive when the game code behind
// the option is not the one expected, and says so next to them
class PatchGuard {
public:
  explicit PatchGuard(CodePatches::Id id);
  ~PatchGuard();

private:
  bool unavailable;
};
void ShowWarnMarker(const char *desc);
// returns true only after the player answers Yes in the popup
// kind: what the question is remembered as, the label without one
bool ConfirmButton(const char *label, const char *question, const ImVec2 &size = ImVec2(0.0f, 0.0f),
                   const char *kind = nullptr);

// Questions the player does not want to see again
bool AskSkipped(const std::string &id);
void SkipAsking(const std::string &id);
void AskEverythingAgain();
// the box of a question, ticked is kept until the answer is yes
void NeverAskBox(bool &ticked);
// developer items: Player tab, mode lists, manual name inputs
bool DeveloperMode();
std::string ToLowerUTF8(const char *text);
// writes our key of a game action into the game's profile when it changes
void SyncGameKey(const int *var, EGameAction action);

// A search field that ignores the case of any letters. ImGuiTextFilter alone
// does that only for latin ones, so lists keep lowered copies of their names.
class SearchFilter {
public:
  void Draw(const char *label, float width = 0.0f) { input.Draw(label, width); }
  // true on Enter
  bool DrawHint(const char *label, const char *hint) {
    return ImGui::InputTextWithHint(label, hint, input.InputBuf, IM_ARRAYSIZE(input.InputBuf),
                                    ImGuiInputTextFlags_EnterReturnsTrue);
  }
  void Clear() { input.Clear(); }
  const char *Text() const { return input.InputBuf; }
  // the text goes through ToLowerUTF8 first
  bool Pass(const std::string &lowered);

private:
  ImGuiTextFilter input;
  ImGuiTextFilter lower;
  std::string lowerOf;
};
// the inventory has a page for this item category
bool HasInventoryCategory(CTCInventoryBase *inventory, int category);

struct Translation {
  std::string original;
  std::string translate;
  std::string note;
  std::string crash;
  std::string limited;
};

struct DictionaryInfo {
  std::string filename;
  std::map<std::string, Translation> &dictionary;
};

extern std::map<std::string, Translation> object_dir;
extern std::map<std::string, Translation> crt_dir;
extern std::map<std::string, Translation> attack_dir;
extern std::map<std::string, Translation> brain_dir;
extern std::map<std::string, Translation> expressions_dir;
extern std::map<std::string, Translation> creature_animations_dir;
extern std::map<std::string, Translation> factions_dir;
extern std::map<std::string, Translation> building_dir;
extern std::map<std::string, Translation> holysites_dir;
extern std::map<std::string, Translation> quests_dir;
extern std::map<std::string, Translation> weapons_dir;
extern std::map<std::string, Translation> sounds_dir;

extern std::map<std::string, Translation> creature_modes_dir;
extern std::map<std::string, Translation> player_modes_dir;

// what the creatures do, by the names of the classes of the game
extern std::map<std::string, Translation> goal_activities_dir;
extern std::map<std::string, Translation> goal_actions_dir;
extern std::map<std::string, Translation> goal_modes_dir;

extern std::map<std::string, std::string> object_original_to_id;
extern std::map<std::string, std::string> crt_original_to_id;

// bumped by LoadAllDictionaries
extern int dictionaryGeneration;

// entry by key or by original name
template <typename K, typename V>
std::pair<K, V> findValue(const std::map<K, V> &map, const std::string &value) {
  const auto *entry = FindEntry(map, value, dictionaryGeneration);
  return entry ? std::pair<K, V>(*entry) : std::pair<K, V>();
}

// The translation of an entry, by key or by original name, without copying it.
// Null if there is no such entry
inline const std::string *TranslationOf(const std::map<std::string, Translation> &map,
                                        const std::string &value) {
  const auto *entry = FindEntry(map, value, dictionaryGeneration);
  return entry ? &entry->second.translate : nullptr;
}

// Shown names of a list that does not change, made again only when the
// dictionaries do
class ListNames {
public:
  template <typename Name>
  const std::vector<std::string> &Get(int count, Name name) {
    if (generation != dictionaryGeneration) {
      generation = dictionaryGeneration;
      names.clear();
      for (int i = 0; i < count; ++i)
        names.push_back(name(i));
    }
    return names;
  }

private:
  int generation = -1;
  std::vector<std::string> names;
};

template <typename K, typename V>
std::pair<K, V> getByKey(const std::map<K, V> &map, const K &key) {
  auto it = map.find(key);
  if (it != map.end()) {
    return *it;
  }
  return std::pair<K, V>();
}

// null if the list has no such id
const Translation *getById(const std::map<std::string, Translation> &map, int id);

template <typename K, typename V>
bool isPairEmpty(const std::pair<K, V> &pair) {
  return pair.first.empty();
}

// An action on a component of the thing, from the next world update. Skipped if
// the thing or the component is gone by then
template <typename TC, typename Action>
void QueueOnTC(CThing *thing, ETCInterfaceType type, Action action) {
  WorldActions::QueueOnThing(thing, [type, action](CWorld *, CThing *thing) mutable {
    if (TC *component = (TC *)thing->GetTC(type))
      action(component);
  });
}

// Index of a game definition by its name, -1 if the game has none
int DefIndex(const char *name);
// Whether the game has a definition with this number
bool HasDefIndex(int index);
// Number fields that keep what is typed within the bounds. A value the game has
// set itself is not touched until the player edits it
bool LimitedFloat(const char *label, float *value, float min, float max);
bool LimitedInt(const char *label, int *value, int min, int max, int step = 1);
// False if the game has no such brain
bool SetBrain(CThing *creature, const char *name);
// The name of the creature's brain, empty if it has none
std::string CreatureBrain(CThing *creature);
// False if there is no thing or it has no place in the world
bool ReadPosition(CThing *thing, CVector &position);
// Moves the thing there from the next world update
void QueueMove(CThing *thing, const CVector &position);

std::vector<CThing*> GetRegionThings(int type);
// the same into a vector kept between frames
void GetRegionThings(int type, std::vector<CThing*> &result);
// The thing if it is still in the region's list of that type, else null
CThing *RegionThing(CThing *thing, int type);
CTCVillage *NearestVillage();
bool IsDeadOrBody(const CThing* thing);
// chest buttons and the item list of a container object
// brings back the spell effect swaps from user.ini, from the world update
void RestoreEffectSwaps();
// finds the invisible walls around the hero, from the world update
void UpdateNavWalls();
void DrawContainer(CThing *object);
void DrawReadable(CThing *object);
std::vector<CThing*> GetRegionDeadCreatures(CThingSearchTools* search);
void GetRegionDeadCreatures(CThingSearchTools* search, std::vector<CThing*> &result);
void LoadAllDictionaries();

// The building window of the editor camera
extern bool buildWindowOpen;
void DrawBuildWindow();
// Stops the building preview from following the camera
void HoldGhost();
// Move or turn, axes and snapping of the arrows
void DrawGizmoOptions(CThing *thing);
// False for the hero and whatever someone holds or wears
bool CanDelete(CThing *thing);
// from the next world update, if it may still be deleted then
void DeleteThing(CThing *thing, const std::string &name);
// "Show" checkbox of the creature spawner and list
extern bool previewCreatures;
void DrawCreaturePreviewToggle();
// Takes the thing as if it was clicked in the world
void SelectThing(CThing *thing, int type);
// Call inside the window of a card: when it gets the focus, the arrows of the
// editor camera go to its thing
void CardFocused(CThing *thing, bool &wasFocused);

// SameLine, but to the next line if a button with this label does not fit
void SameLineIfFits(const std::string &label);

void DrawCharacterModels(CThing *thing, bool hero, const char *ownLabel = nullptr);
void DrawEyeModels(CThing *thing, bool hero, const char *ownLabel = nullptr);
// Looks of the weapons in the carry slots
// only draws one kind of weapon; with a label there is no help marker
const int meleeOnly = 0, rangedOnly = 1;
void DrawWeaponModels(CThing *holder, bool hero, int only = -1, const char *ownLabel = nullptr);
void DrawCustomModel(CThing *thing, int &model, bool item);
// the same laid out as rows of a card of the new menu
void DrawCardModel(CThing *thing, int &model, bool item);
void DrawContainerCard(CThing *object, bool &picking);
// Position, rotation and health of a thing as clipboard text
void CopyThing(CThing *thing);
void PasteThing(CThing *thing);
// Ctrl+V of such a text into the field just drawn; true if the thing took it
bool PasteIntoField(CThing *thing);
void DrawReadableCard(CThing *object);
