#include "ApiCommon.h"
#include "../../menu/ItemParts.h"
#include "../../ui/Strings.h"
#include <algorithm>

// Giving items by the kind and the set, and the augmentations of the weapon.
// Both go through the same functions as the items section of the menu

namespace Api {

namespace {

// the group of every category at once, as the button of the menu has it
const int allGroup = 25;

// one giving runs at a time, a task waits for its turn
int StartGroup(lua_State *L, int group, int count, lua_CFunction again) {
  CThing *hero = Hero(L);
  if (GivingNow())
    return Busy(L, again);
  StartGiving(hero, group, count);
  return 0;
}

int Count(lua_State *L) {
  const int count = lua_isnoneornil(L, 2) ? 1 : Integer(L, 2, "count");
  if (count < 1 || count > 999)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "count");
  return count;
}

int GiveAll(lua_State *L) { return StartGroup(L, allGroup, 1, GiveAll); }

int GiveKind(lua_State *L) {
  const int count = Count(L);
  return StartGroup(L, giveKindGroupBase + Test(L, 1)->item, count, GiveKind);
}

int GiveSuit(lua_State *L) { return StartGroup(L, giveSuitGroupBase + Test(L, 1)->item, 1, GiveSuit); }

int KindItems(lua_State *L) {
  const std::vector<int> &rows = GiveGroupRows(giveKindGroupBase + Test(L, 1)->item);
  lua_createtable(L, static_cast<int>(rows.size()), 0);
  for (size_t i = 0; i < rows.size(); i++) {
    lua_pushstring(L, giveItems[rows[i]].name);
    lua_rawseti(L, -2, i + 1);
  }
  return 1;
}

// what the menu writes under the button
int Given(lua_State *L) {
  const int state = givePotionState.load();
  int total = 0, added = 0, failed = 0, existing = 0, skipped = 0, learned = 0, styles = 0;
  if (state) {
    for (const int row : GiveGroupRows(givePotionGroups.load())) {
      const int result = giveItemResults[row].load();
      total++;
      added += result == 1;
      failed += result == 2 || result == 7;
      existing += result == 4;
      skipped += result == 5 || result == 6;
      learned += result == 8;
      styles += result == 9;
    }
  }
  lua_createtable(L, 0, 9);
  const auto flag = [L](const char *name, bool value) {
    lua_pushboolean(L, value);
    lua_setfield(L, -2, name);
  };
  const auto number = [L](const char *name, int value) {
    lua_pushinteger(L, value);
    lua_setfield(L, -2, name);
  };
  flag("running", GivingNow());
  flag("stopped", state == 4);
  number("total", total);
  number("added", added);
  number("failed", failed);
  number("existing", existing);
  number("skipped", skipped);
  number("learned", learned);
  number("styles", styles);
  return 1;
}

int StopGiving(lua_State *) {
  giveItemCancel.store(true);
  return 0;
}

// ---- augmentations of the weapon in the hands

CThing *Weapon(lua_State *L) {
  CThing *weapon = AugmentedWeapon(Hero(L));
  if (!weapon)
    Fail(L, "unavailable", "api_no_weapon", "the hero has no such weapon");
  return weapon;
}

CTCObjectAugmentations *Slots(lua_State *L) {
  return (CTCObjectAugmentations *)Weapon(L)->GetTC(TCI_OBJECT_AUGMENTATIONS);
}

int SlotNumber(lua_State *L) {
  const int slot = Integer(L, 2, "slot");
  if (slot < 1 || slot > Slots(L)->GetNumberOfSlots())
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "slot");
  return slot - 1;
}

std::string AugmentationId(int i) {
  return i == 0 ? "none" : IdOf(AugmentationList()[i - 1].second.c_str(), "OBJECT_");
}

int Slot(lua_State *L) {
  const int slot = SlotNumber(L);
  const std::string current = SlotAugmentation(Slots(L), slot);
  std::string id = current.empty() ? AugmentationId(0) : current;
  const auto &list = AugmentationList();
  for (size_t i = 0; i < list.size(); i++) {
    if (list[i].second == current)
      id = AugmentationId(static_cast<int>(i) + 1);
  }
  lua_pushstring(L, id.c_str());
  return 1;
}

int SetSlot(lua_State *L) {
  const int slot = SlotNumber(L);
  const int chosen = lua_isnoneornil(L, 3) ? 0 : ItemArg(L, 3, "augmentations");
  if (chosen)
    AttachAugmentation(Weapon(L), AugmentationList()[chosen - 1].second.c_str(), slot);
  else
    RemoveAugmentation(Weapon(L), slot);
  return Applied(L);
}

int SlotCount(lua_State *L) {
  lua_pushinteger(L, Slots(L)->GetNumberOfSlots());
  return 1;
}

int DamageMultiplier(lua_State *L) {
  lua_pushnumber(L, Slots(L)->GetDamageMultiplier());
  return 1;
}

int ExperienceMultiplier(lua_State *L) {
  lua_pushnumber(L, Slots(L)->GetExperienceMultiplier());
  return 1;
}

void RegisterSources() {
  Items kinds;
  kinds.count = [](int) { return static_cast<int>(numGiveKinds); };
  kinds.id = [](int, int i) { return std::string(giveKindIds[i]); };
  kinds.name = [](int, int i) { return GiveKindName(i); };
  Source("item_groups", kinds);

  Items augmentations;
  augmentations.count = [](int) { return static_cast<int>(AugmentationList().size()) + 1; };
  augmentations.id = [](int, int i) { return AugmentationId(i); };
  augmentations.name = [](int, int i) {
    if (!i)
      return AugmentationId(0);
    const auto entry = object_dir.find(AugmentationList()[i - 1].first);
    return entry == object_dir.end() ? AugmentationId(i) : entry->second.translate;
  };
  augmentations.definition = [](int, int i) { return i ? AugmentationList()[i - 1].second : std::string(); };
  Source("augmentations", augmentations);
}

} // namespace

void RegisterItems() {
  RegisterSources();
  Bind("inventory_give_all", {nullptr, nullptr, GiveAll});
  Bind("inventory_given", {nullptr, nullptr, Given});
  Bind("inventory_stop_giving", {nullptr, nullptr, StopGiving});
  Bind("group_items", {nullptr, nullptr, KindItems});
  Bind("group_give", {nullptr, nullptr, GiveKind});
  Bind("suit_give", {nullptr, nullptr, GiveSuit});
  Bind("augment_slot", {Slot, SetSlot});
  Bind("augment_count", {SlotCount});
  Bind("augment_damage", {DamageMultiplier});
  Bind("augment_experience", {ExperienceMultiplier});
}

} // namespace Api
