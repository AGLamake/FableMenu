#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Widgets.h"
#include "../ThemeSpec.h"
#include "../../CodePatches.h"
#include "../../Favorites.h"
#include "../../Travel.h"
#include "../../menu/SearchList.h"
#include "../../menu/WorldParts.h"

// Places, Cullis Gates, the map marker, the Guild Seal, followers and the region

namespace {

const unsigned flags = FnInGame | FnPinnable;

std::string SiteName(const std::string &name) { return ListName(holysites_dir, name); }

const SearchRows &Sites() {
  static SearchList sites;
  return sites.Get([](SearchRows &rows) {
    for (const char *name : szHolySites)
      AddSearchRow(rows, 0, SiteName(name), name);
  });
}

bool CanTeleport() { return !GetMenu().m_bForceLoadRegion; }
bool Idle() { return !Travel::Busy(); }

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

// a name at the left, its control at the right edge; returns with the cursor there
void RightOf(const std::string &name, float control) {
  const float left = ImGui::GetCursorPosX();
  const float width = ImGui::GetContentRegionAvail().x;
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(name.c_str());
  ImGui::SameLine();
  ImGui::SetCursorPosX((std::max)(ImGui::GetCursorPosX(), left + width - control));
}

void Places(const std::string &) {
  static char find[64] = "";
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputTextWithHint("##find", NewMenuText("NewMenu", "travel_search").c_str(), find, IM_ARRAYSIZE(find));

  const std::string lowered = ToLowerUTF8(find);
  std::vector<const SearchRow *> shown;
  for (const SearchRow &row : Sites())
    if (row.search.find(lowered) != std::string::npos)
      shown.push_back(&row);

  Favorites::First("places", shown, [](const SearchRow *row) { return row->value; });
  if (shown.empty()) {
    ImGui::TextDisabled("%s", NewMenuText("NewMenu", "nothing_found").c_str());
  } else {
    const ImGuiStyle &style = ImGui::GetStyle();
    const std::string &go = NewMenuText("NewMenu", "travel_go");
    const float button = ImGui::CalcTextSize(go.c_str()).x + style.FramePadding.x * 2;
    ImGui::BeginChild("##places", {0.0f, ListHeight((int)shown.size(), ImGui::GetFrameHeightWithSpacing())});
    ImGui::BeginDisabled(!CanTeleport());
    for (const SearchRow *row : shown) {
      ImGui::PushID(row->value.c_str());
      FavoriteStar("places", row->value, ImGui::GetFrameHeight());
      ImGui::SameLine();
      RightOf(SiteName(row->value), button);
      if (MenuButton(go.c_str()))
        TeleportToSite(row->value);
      ImGui::PopID();
    }
    ImGui::EndDisabled();
    ImGui::EndChild();
    ListDone();
  }
  // a name the list does not have can be typed in the search
  const std::string typed = ThemeSpec::Trimmed(find);
  const bool known = std::any_of(Sites().begin(), Sites().end(), [&typed](const SearchRow &row) {
    return row.value == typed;
  });
  if (!typed.empty() && !known) {
    const ImGuiStyle &style = ImGui::GetStyle();
    const std::string &go = NewMenuText("NewMenu", "travel_go");
    const float button = ImGui::CalcTextSize(go.c_str()).x + style.FramePadding.x * 2;
    ImGui::BeginDisabled(!CanTeleport());
    RightOf(FormatText(GetLang().ReadString("Lists", "list_use_typed", "Use as typed: %s").c_str(), typed.c_str()),
            button);
    if (MenuButton((go + "##typed").c_str()))
      TeleportToSite(typed);
    ImGui::EndDisabled();
  }
}

void Portals(const std::string &) {
  static double nextScan = 0.0;
  if (ImGui::GetTime() >= nextScan) {
    nextScan = ImGui::GetTime() + 1.0;
    WorldActions::Queue([](CWorld *world) { Travel::ScanPortals(world); });
  }
  DrawFunction("portall");
  if (Travel::OpenedTeleporters() >= 0)
    Note(GetLang().ReadString("World", "travel_teleporters_opened", "Opened now / active:") + " " +
         std::to_string(Travel::OpenedTeleporters()) + " / " + std::to_string(Travel::TotalTeleporters()));
  Note(GetLang().ReadString("Portals", "help",
      "A ticked gate is active, and stays so in the save. A greyed one was not found in the world. Travelling ahead of the story can break quests."));

  ImGui::BeginDisabled(Travel::Busy());
  for (int i = 0; i < Travel::numPortals; ++i) {
    const int state = Travel::PortalState(i);
    bool open = state > 0;
    ImGui::PushID(i);
    ImGui::BeginDisabled(state < 0);
    RightOf(GetLang().ReadString("Portals", Travel::portals[i].key, Travel::portals[i].name), SwitchWidth());
    if (Switch("##gate", &open))
      WorldActions::Queue([i, open](CWorld *world) { Travel::SetPortal(world, i, open); });
    ImGui::EndDisabled();
    ImGui::PopID();
  }
  ImGui::EndDisabled();
}

void MarkState(const std::string &) {
  if (Travel::MarkerFailed())
    Note(GetLang().ReadString("World", "travel_marker_failed", "Could not place the marker here."));
}

// where the Guild Seal sends the hero back now
void RecallState(const std::string &) {
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  if (!script)
    return;
  CVector recall;
  script->GetGuildSealRecallPos(&recall);
  if (recall.X == 0.0f && recall.Y == 0.0f && recall.Z == 0.0f) {
    Note(GetLang().ReadString("World", "travel_recall_none", "Not set"));
    return;
  }
  char text[64];
  sprintf_s(text, "%.1f, %.1f, %.1f", recall.X, recall.Y, recall.Z);
  Note(text);
}

void FollowerState(const std::string &) {
  if (Travel::Followers() >= 0)
    Note(GetLang().ReadString("World", "travel_followers", "Followers:") + " " + std::to_string(Travel::Followers()));
}

std::function<void()> Queue(Travel::Action action) {
  return [action] { Travel::Request(action); };
}

bool CanUseMarker() { return Idle() && Travel::HasMarker(); }
bool CanRestoreRecall() { return Idle() && Travel::HasPreviousRecall(); }

} // namespace

void RegisterTravelSection() {
  RegisterFunctions({
      FnBlock("~places", FnInGame, Places),

      FnBlock("~portals", FnInGame, Portals),
      When(Idle, FnButton("portall", flags | FnConfirm, Queue(Travel::Action::OpenTeleporters))),

      When(Idle, FnButton("mark", flags, Queue(Travel::Action::PlaceMarker))),
      When(CanUseMarker, FnButton("marktp", flags, Queue(Travel::Action::GoToMarker))),
      When(CanUseMarker, FnButton("markoff", flags, Queue(Travel::Action::RemoveMarker))),
      FnBlock("~markstate", FnInGame, MarkState),
      When(Idle, FnButton("recall", flags, Queue(Travel::Action::SetRecallHere))),
      When(CanRestoreRecall, FnButton("recallback", flags, Queue(Travel::Action::RestoreRecall))),
      FnBlock("~recallstate", FnInGame, RecallState),
      When(Idle, FnButton("gather", flags, Queue(Travel::Action::GatherFollowers))),
      FnBlock("~followerstate", FnInGame, FollowerState),

      FnToggle("qreg", flags, [] { return NGlobalConsole::GEnableRegionLockingSaveSystem; },
               [](bool on) {
                 NGlobalConsole::GEnableRegionLockingSaveSystem = on;
                 RememberToggle(RT_QUEST_REGIONS, on);
               }),
      When([] { return CodePatches::Available(CodePatches::NoRegionBounds); },
           FnToggle("nobounds", flags, [] { return disableRegionBounds; },
                    [](bool on) {
                      disableRegionBounds = on;
                      SetRegionBoundsDisabled(on);
                      RememberToggle(RT_NO_REGION_BOUNDS, on);
                    })),
      FnButton("reload", flags,
               [] {
                 WorldActions::Queue([](CWorld *) {
                   if (CWorldMap *map = CThing::GetWorldMap())
                     map->ReloadCurrentRegion();
                 });
               }),
  });
}
