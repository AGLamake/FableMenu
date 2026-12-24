#include "MenuCommon.h"
#include "MakeParts.h"
#include "WorldParts.h"
#include "SearchList.h"
#include "DefNames.h"
#include "ThingCards.h"
#include "../script/LuaThing.h"
#include "../../fable/GameAccess.h"

static bool takeShopGoods = false;

bool TakeShopGoods() { return takeShopGoods; }

// vtable of CTCActionUsePutInInventory
static const uintptr_t PUT_IN_INVENTORY = 0x123F3CC;

// CTCActionUseBase: its definition, which the game reads without a check, and whether it can be used now
static const int USE_DEF = 0xC, USE_ENABLED = 0x10;
// CTCTargeted: what it can be aimed at for, 1 is the action key
static const int TARGET_FLAGS = 0xC;
static const unsigned TARGET_USE = 1;

template <typename T> static T &Field(CTCBase *component, int offset) {
  return *reinterpret_cast<T *>(reinterpret_cast<char *>(component) + offset);
}

// What the game looks at when the action key is pressed on a thing of the counter
static void LogShopItem(CThing *item) {
  CTCBase *action = item->GetTC(TCI_ON_ACTION_USE);
  const char *use = !action ? "none"
                    : *reinterpret_cast<uintptr_t *>(action) == PUT_IN_INVENTORY ? "take" : "other";
  CTCBase *stock = item->GetTC(TCI_STOCK_ITEM);
  CTCBase *carry = item->GetTC(TCI_CARRYABLE);
  CTCBase *targeted = item->GetTC(TCI_TARGETED);
  LogInfo("  %s: action %s (%p), usable %d, target %X, carried %d, on sale %d, scripted %d",
          LuaThing::DefName(item).c_str(), use,
          action ? *reinterpret_cast<void **>(action) : nullptr,
          action ? Field<unsigned char>(action, USE_ENABLED) : -1,
          targeted ? Field<unsigned>(targeted, TARGET_FLAGS) : 0,
          carry && *reinterpret_cast<int *>(reinterpret_cast<char *>(carry) + 0x10),
          stock && *(reinterpret_cast<char *>(stock) + 0xD),
          item->HasTC(TCI_ACTION_USE_SCRIPTED_HOOK));
}

void SetTakeShopGoods(bool take) {
  takeShopGoods = take;
  CodePatches::Set(CodePatches::TakeStockItems, take);
  // queued first: the list of the region is read on the game thread
  WorldActions::Queue([take](CWorld *) {
    int objects = 0, goods = 0, had = 0, added = 0, removed = 0;
    for (CThing *item : GetRegionThings(5)) {
      objects++;
      if (!item->HasTC(TCI_STOCK_ITEM))
        continue;
      goods++;
      if (take) {
        if (item->HasTC(TCI_ON_ACTION_USE)) {
          had++;
        } else {
          CCharString addToInventory((char *)"CTCActionUsePutInInventory");
          item->AddTC(&addToInventory, 0, 0);
          CTCBase *action = item->GetTC(TCI_ON_ACTION_USE);
          if (action && !Field<void *>(action, USE_DEF))
            item->RemoveTC(TCI_ON_ACTION_USE);
          else if (action)
            added++;
        }
        CTCBase *targeted = item->GetTC(TCI_TARGETED);
        if (targeted && item->HasTC(TCI_ON_ACTION_USE))
          Field<unsigned>(targeted, TARGET_FLAGS) |= TARGET_USE;
        LogShopItem(item);
      } else if (item->HasTC(TCI_ON_ACTION_USE)) {
        item->RemoveTC(TCI_ON_ACTION_USE);
        removed++;
      }
    }
    if (take)
      LogInfo("Shop goods can be taken: %d objects in this location, %d goods, "
              "%d got the action, %d had one, %d failed",
              objects, goods, added, had, goods - added - had);
    else
      LogInfo("Shop goods locked again: %d objects in this location, %d goods, %d locked",
              objects, goods, removed);
  });
}

void QueueObject(int id, const CVector &position) {
  if (!ThingTransform::Valid(position)) {
    LogWarning("Object %d is not created, the position is wrong", id);
    return;
  }
  WorldActions::Queue([id, at = position](CWorld *) mutable {
    CreateThing(id, &at, 0, 0, 0, "newObj");
  });
}

void FableMenu::DrawObjectsTab() {
  static CVector position = {};
  static int objectId = 0;
  CPlayer *player =
      Game::MainPlayer();

  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Objects", "obj_spawner_text", "Object Spawner")
              .c_str())) {
    ImGui::TextWrapped("%s", GetLang()
                           .ReadString("Objects", "obj_spawn_position",
                                       "Spawn Position (X | Y | Z)")
                           .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::InputFloat3("", &position.X);
    ImGui::PopItemWidth();
    if (ImGui::Button(GetLang()
                          .ReadString("Objects", "obj_get_player_pos",
                                      "Get Player Position")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      ReadPosition(Game::Hero(), position);
    }

    ImGui::Text(
        "%s", GetLang().ReadString("Objects", "obj_name", "Object Name").c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang()
                       .ReadString("Objects", "obj_help",
                                   "Pick from the list: typing searches it. An internal name or an ID can be typed too.")
                       .c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    static SearchList objects;
    const Translation *named = getById(object_dir, objectId);
    SearchPick pick;
    if (SearchCombo("##object", named ? named->translate : objectId > 0 ? std::to_string(objectId) : "",
                    objects.Get([](SearchRows &rows) { AddSearchRows(rows, object_dir); }), objectId, pick, true))
      objectId = pick.typed ? TypedDef(pick.value) : DefIndex(pick.value.c_str());
    ImGui::PopItemWidth();

    ImGui::InputInt(
        GetLang().ReadString("Objects", "obj_id", "Object ID").c_str(),
        &objectId);

    const Translation *object = objectId > 0 ? getById(object_dir, objectId) : nullptr;
    const bool crashes = object && object->crash == "1";
    if (crashes)
      ImGui::TextColored(
          ImVec4(1.f, 0.3f, 0.3f, 1.f),
          "%s", GetLang()
              .ReadString("Objects", "obj_crash_warning",
                          "This object is known to crash the game!")
              .c_str());
    const bool valid = HasDefIndex(objectId);
    bool create = false;
    if (!valid) {
      ImGui::TextWrapped(
          "%s", GetLang()
              .ReadString("Objects", "obj_invalid_id", "Invalid object ID!")
              .c_str());
    } else {
      const char *label = GetLang().ReadString("Objects", "obj_create", "Create Object").c_str();
      create = crashes ? ConfirmButton(label,
                                       GetLang().ReadString("Objects", "obj_crash_warning",
                                                            "This object is known to crash the game!").c_str(),
                                       ImVec2(0.0f, 0.0f), "crash")
                       : ImGui::Button(label);
    }
    if (create) {
      LogDebug("Creating object %d", objectId);
      if (crashes)
        LogWarning("Object %d is marked as crashing the game", objectId);
      QueueObject(objectId, position);
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Objects", "obj_region_buildings", "Region Buildings")
              .c_str())) {
    static ThingCards<ObjectDataWindow> cards;
    static DefNameCache buildingNames;
    static std::vector<CThing *> regionBuildings;
    GetRegionThings(3, regionBuildings);
    cards.Keep(regionBuildings);
    size_t buildingCount = regionBuildings.size();

    // counted again only when the buildings change
    static std::vector<CThing *> countedBuildings;
    static int shopsCount = 0;
    if (countedBuildings != regionBuildings) {
      countedBuildings = regionBuildings;
      shopsCount = 0;
      for (auto building : regionBuildings) {
        if (building->HasTC(TCI_SHOP))
          shopsCount++;
      }
    }
    ImGui::Text(
        GetLang()
            .ReadString("Objects", "obj_shops_in_region", "Shops In Region: %d")
            .c_str(),
        shopsCount);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Objects", "obj_buildings_bulk_help",
        "These buttons act on the current location: open doors, evict residents or transfer ownership of buyable buildings. They can affect quests and property; save first.").c_str());
    ImGui::Separator();
    if (ImGui::Button(
            GetLang()
                .ReadString("Objects", "obj_unlock_doors", "Unlock All Doors")
                .c_str())) {
      for (auto object : GetRegionThings(5)) {
        if (object->HasTC(TCI_DOOR) && object->HasTC(TCI_ANIMATION))
          QueueOnTC<CTCDoor>(object, TCI_DOOR,
                             [](CTCDoor *door) { door->Open(true); });
      }
    }
    ImGui::SameLine();
    const std::string &houseWarning = GetLang().ReadString(
        "Confirm", "confirm_house",
        "Changing who owns or lives in buildings can break your savegame. "
        "Continue?");
    if (ConfirmButton(GetLang()
                          .ReadString("Objects", "obj_evict_residents",
                                      "Evict All Residents")
                          .c_str(),
                      houseWarning.c_str())) {
      for (auto building : regionBuildings) {
        if (building->HasTC(TCI_BUYABLE_HOUSE))
          QueueOnTC<CTCBuyableHouse>(building, TCI_BUYABLE_HOUSE,
                                     [](CTCBuyableHouse *house) { house->Evict(); });
      }
    }
    ImGui::SameLine();
    if (ConfirmButton(
            GetLang()
                .ReadString("Objects", "obj_own_buildings", "Own All Buildings")
                .c_str(),
            houseWarning.c_str())) {
      for (auto building : regionBuildings) {
        if (building->HasTC(TCI_BUYABLE_HOUSE))
          QueueOnTC<CTCBuyableHouse>(building, TCI_BUYABLE_HOUSE,
                                     [](CTCBuyableHouse *house) { house->SetOwnedByPlayer(true); });
      }
    }
    if (buildingCount != 0) {
      ImGui::BeginChild("##regionBuildingList",
                        {0, -ImGui::GetFrameHeightWithSpacing() + 400}, true);
      const std::string openData =
          GetLang().ReadString("Objects", "obj_open_data", "Open Data");
      ImGuiListClipper clipper;
      clipper.Begin((int)buildingCount);
      while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
          const DefName &name = buildingNames.Get(regionBuildings[i], building_dir);
          ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.15f, 0.75f, 0.35f, 1.0f));
          ImGui::LabelText("", "%s", name.display.c_str());
          ImGui::PopStyleColor();
          ImGui::SameLine();
          ImGui::PushID(i);
          if (ImGui::Button(openData.c_str()))
            cards.Toggle(regionBuildings[i], {true});
          ImGui::PopID();
        }
      }
      ImGui::EndChild();

      // open cards stay while their row is scrolled out
      cards.ForEach<CThing>([this](CThing *building, auto &card) {
        const std::string title = CardTitle(
            buildingNames.Get(building, building_dir).display, "building", card.number);
        DrawObjectData(title.c_str(), building, card.window);
        return card.window.isOpen;
      });
    }
  }

  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Objects", "obj_region_objects", "Region Objects")
              .c_str())) {
    static ThingCards<ObjectDataWindow> cards;
    static std::vector<CThing *> allObjects;
    GetRegionThings(5, allObjects);
    cards.Keep(allObjects);
    static SearchFilter filter;
    bool take = TakeShopGoods();
    bool stockChanged;
    {
      PatchGuard guard(CodePatches::TakeStockItems);
      stockChanged = ImGui::Checkbox(GetLang()
                                         .ReadString("Objects", "obj_can_take_shop",
                                                     "Can Take Shop Items")
                                         .c_str(),
                                     &take);
    }
    if (stockChanged)
      SetTakeShopGoods(take);
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Objects", "obj_stock_help",
        "Changes how stock items in the current location can be picked up. Switching it off also removes their action-use component; use caution with shops.").c_str());
    ImGui::Separator();
    ImGui::Text(
        "%s", GetLang().ReadString("Objects", "obj_list_search", "Search").c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    filter.Draw("##rolist");
    ImGui::PopItemWidth();
    ImGui::BeginChild("##regionObjectsList",
                      {0, -ImGui::GetFrameHeightWithSpacing() + 400}, true);
    // Names come from the game, so they are read again only when the
    // region's objects or the dictionaries change, and filtered again only
    // when the search text changes
    struct ObjectName {
      std::string display;
      std::string search;
    };
    static std::vector<CThing *> namedObjects;
    static std::vector<ObjectName> names;
    static int namesGeneration = -1;
    static std::vector<int> shown;
    static std::string shownFilter;
    static DefNameCache objectNames;
    const bool renamed =
        namedObjects != allObjects || namesGeneration != dictionaryGeneration;
    if (renamed) {
      namedObjects = allObjects;
      namesGeneration = dictionaryGeneration;
      names.clear();
      // objects come and go, but the names are kept per definition
      for (CThing *object : allObjects) {
        const DefName &name = objectNames.Get(object, object_dir);
        names.push_back({name.display, name.search});
      }
    }
    if (renamed || shownFilter != filter.Text()) {
      shownFilter = filter.Text();
      shown.clear();
      for (int i = 0; i < (int)names.size(); ++i) {
        if (filter.Pass(names[i].search))
          shown.push_back(i);
      }
    }

    const std::string openData =
        GetLang().ReadString("Objects", "obj_open_data", "Open Data");
    ImGuiListClipper clipper;
    clipper.Begin((int)shown.size());
    while (clipper.Step()) {
      for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
        const int i = shown[row];
        ImGui::PushStyleColor(ImGuiCol_Text,
                              ImVec4(0.15f, 0.75f, 0.35f, 1.0f));
        ImGui::LabelText("", "%s", names[i].display.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::PushID(i);
        if (ImGui::Button(openData.c_str()))
          cards.Toggle(allObjects[i], {true});
        ImGui::PopID();
      }
    }

    ImGui::EndChild();

    // open cards stay while their row is scrolled or filtered out
    cards.ForEach<CThing>([this](CThing *object, auto &card) {
      const std::string title = CardTitle(
          objectNames.Get(object, object_dir).display, "object", card.number);
      DrawObjectData(title.c_str(), object, card.window);
      return card.window.isOpen;
    });
  }
}
