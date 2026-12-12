#include "NewMenu.h"
#include "FunctionRegistry.h"
#include "Layout.h"
#include "MenuSearch.h"
#include "MenuState.h"
#include "MovedWindow.h"
#include "PinList.h"
#include "Rows.h"
#include "Strings.h"
#include "Theme.h"
#include "Widgets.h"
#include "sections/Sections.h"
#include "../menu/MenuCommon.h"

using namespace LayoutSpec;

namespace {

bool loaded = false;
std::string openSection;
std::map<std::string, int> openTab;
std::set<std::string> toggled;
std::vector<std::string> pins;

char find[128] = {};
// Ctrl+K was pressed
bool toFind = false;
// what the results below were found for
std::string searched;
std::string searchedLang;
bool searchedDeveloper = false;
std::vector<SearchEntry> entries;
std::vector<int> results;

std::string flashId;
double flashUntil = 0.0;
bool flashScroll = false;

std::string hintName;
std::string hint;
// the body starts from the top after a change of page
bool toTop = false;
int lastFrame = -1;

void Load() {
  if (loaded)
    return;
  loaded = true;
  RegisterHomeSection();
  RegisterHeroSection();
  RegisterSettingsSection();
  RegisterItemsSection();
  RegisterWorldSection();
  RegisterTravelSection();
  RegisterCameraSection();
  RegisterQuestSection();
  RegisterMakeSection();
  RegisterNearSection();
  RegisterVillageSection();
  openSection = SettingsMgr->sOpenSection;
  toggled = MenuState::ParseList(SettingsMgr->sToggledBlocks);
  pins = ParsePins(SettingsMgr->sPins, [](const std::string &id) {
    MenuState::Place place;
    return MenuState::FindPlace(MenuLayout(), id, place);
  });
}

void Save() {
  SettingsMgr->sOpenSection = openSection;
  SettingsMgr->sToggledBlocks = MenuState::JoinList(toggled);
  SettingsMgr->SaveMenuState();
}

void PageChanged() {
  toTop = true;
  CancelConfirm();
}

const std::string &Title(const std::string &key) { return NewMenuText("NewMenu", key); }

void NotMoved() {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", Title("not_moved").c_str());
  ImGui::PopTextWrapPos();
}

void Rail(const std::vector<Section> &layout, int at, bool developer) {
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {ImGui::GetStyle().ItemSpacing.x, 3.0f});
  // the rail of a narrow panel has no room for the names
  const bool narrow = ImGui::GetContentRegionAvail().x < ImGui::GetFontSize() * 8.0f;
  const std::string *group = nullptr;
  for (int i = 0; i < (int)layout.size(); i++) {
    const Section &section = layout[i];
    if (!MenuState::Shown(section.dev, developer))
      continue;
    if (group && *group != section.group)
      ThinLine();
    group = &section.group;
    ImGui::PushID(section.id.c_str());
    // a click on the open section leaves the results of the search
    if (RailItem("##item", section.icon.c_str(), Title("sec_" + section.id).c_str(), i == at, narrow) && (i != at || find[0]))
      NewMenu::Open(section.id, openTab[section.id]);
    ImGui::PopID();
  }

  // until every section is here
  ThinLine();
  if (RailItem("##old", "window", Title("old_window").c_str(), GetMenu().m_bOldWindow, narrow))
    GetMenu().m_bOldWindow = !GetMenu().m_bOldWindow;
  ImGui::PopStyleVar();
}

void Tabs(const Section &section, int at, bool developer) {
  const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
  bool first = true;
  for (int i = 0; i < (int)section.tabs.size(); i++) {
    const Tab &tab = section.tabs[i];
    if (!MenuState::Shown(tab.dev, developer) || tab.title.empty())
      continue;
    const std::string &title = Title(tab.title);
    const float width = ImGui::CalcTextSize(title.c_str()).x + ImGui::GetFontSize() * 0.7f;
    if (!first) {
      ImGui::SameLine(0.0f, 2.0f);
      if (ImGui::GetCursorPosX() + width > right)
        ImGui::NewLine();
    }
    first = false;
    ImGui::PushID(i);
    if (TabItem(title.c_str(), i == at) && i != at) {
      openTab[section.id] = i;
      PageChanged();
    }
    ImGui::PopID();
  }
}

// The title of a block, a header that folds it for the folded ones of the layout.
// False if the block is closed
bool BlockTitle(const Block &block) {
  if (block.title.empty())
    return true;
  const std::string &title = Title(block.title);
  if (!block.folded) {
    ImGui::PushFont(HeadingFont());
    ImGui::TextUnformatted(title.c_str());
    ImGui::PopFont();
    return true;
  }
  const bool open = MenuState::IsOpen(toggled, block.title, true);
  if (!FoldHeader(title.c_str(), open))
    return open;
  if (!toggled.erase(block.title))
    toggled.insert(block.title);
  Save();
  return !open;
}

void Items(const std::vector<const Item *> &items) {
  for (const Item *item : items) {
    const MenuFunction *fn = FindFunction(item->id);
    if (!fn)
      continue;
    if (!item->special) {
      DrawRow(*fn);
      continue;
    }
    ImGui::PushID(item->id.c_str());
    // a special block reads the world while it draws
    if (IsAvailable(fn->flags, InGame(), DeveloperMode()))
      fn->draw(item->arg);
    else
      ImGui::TextDisabled("%s", Title("needs_game").c_str());
    NewMenu::MarkRow(item->id);
    ImGui::PopID();
  }
}

void Body(const Tab &tab, bool developer) {
  bool drawn = false;
  for (size_t i = 0; i < tab.blocks.size(); i++) {
    const Block &block = tab.blocks[i];
    const std::vector<const Item *> items = MenuState::ShownItems(block, developer);
    bool moved = false;
    for (const Item *item : items)
      moved = moved || FindFunction(item->id);
    // a titled block shows where its functions will be
    if (items.empty() || (!moved && block.title.empty()))
      continue;
    drawn = true;
    ImGui::PushID((int)i);
    if (BlockTitle(block)) {
      if (moved)
        Items(items);
      else
        NotMoved();
    }
    ThinLine();
    ImGui::PopID();
  }
  if (!drawn)
    NotMoved();
}

// Every function that is in place, with where it stands
void CollectEntries() {
  entries.clear();
  const auto add = [](const std::string &id, const std::string &path, bool dev) {
    const MenuFunction *fn = FindFunction(id);
    if (!fn)
      return;
    dev = dev || (fn->flags & FnDev);
    const std::string &name = NewMenuText("Functions", id);
    if (name.empty())
      return;
    entries.push_back({id, ToLowerUTF8(name.c_str()), ToLowerUTF8(NewMenuText("Functions", id + "_hint").c_str()),
                       path, dev});
  };
  for (const Section &section : MenuLayout())
    for (const Tab &tab : section.tabs) {
      std::string path = Title("sec_" + section.id);
      if (!tab.title.empty())
        path += " \xE2\x80\xBA " + Title(tab.title);
      const bool dev = section.dev || tab.dev;
      for (const Block &block : tab.blocks)
        for (const Item &item : block.items)
          if (!item.special)
            add(item.id, path, dev || block.dev || item.dev);
      for (const std::string &id : tab.inner)
        add(id, path, dev);
    }
}

void Search(bool developer) {
  const std::string lowered = ToLowerUTF8(find);
  const std::string &lang = GetLang().Code();
  if (lowered == searched && lang == searchedLang && developer == searchedDeveloper)
    return;
  searched = lowered;
  searchedLang = lang;
  searchedDeveloper = developer;
  CollectEntries();
  results = SearchMenu(entries, lowered, developer, 30);
}

void GoTo(const std::string &id) {
  MenuState::Place place;
  if (!MenuState::FindPlace(MenuLayout(), id, place))
    return;
  NewMenu::Open(MenuLayout()[place.section].id, place.tab);
  NewMenu::Flash(id);
}

void Results(bool enter) {
  std::string chosen;
  if (results.empty())
    ImGui::TextDisabled("%s", Title("nothing_found").c_str());
  else if (enter)
    chosen = entries[results[0]].id;
  const float line = ImGui::GetTextLineHeight();
  for (int index : results) {
    const SearchEntry &entry = entries[index];
    const std::string &name = NewMenuText("Functions", entry.id);
    ImGui::PushID(entry.id.c_str());
    const ImVec2 at = ImGui::GetCursorScreenPos();
    if (ImGui::Selectable("##result", false, 0, {0.0f, line * 2.0f}))
      chosen = entry.id;
    if (ImGui::IsItemHovered() || (ImGui::GetIO().NavVisible && ImGui::IsItemFocused()))
      NewMenu::SetHint(name, NewMenuText("Functions", entry.id + "_hint"));
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddText(at, ImGui::GetColorU32(ImGuiCol_Text), name.c_str());
    draw->AddText({at.x, at.y + line}, ImGui::GetColorU32(ImGuiCol_TextDisabled), entry.path.c_str());
    ImGui::PopID();
  }
  if (!chosen.empty())
    GoTo(chosen);
}

// The search field; true on Enter
bool FindField() {
  if (toFind) {
    ImGui::SetWindowFocus();
    ImGui::SetKeyboardFocusHere();
    toFind = false;
  }
  ImGui::SetNextItemWidth(-FLT_MIN);
  return ImGui::InputTextWithHint("##find", Title("search").c_str(), find, sizeof(find),
                                  ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_EscapeClearsAll);
}

void HintArea() {
  ThinLine();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(hintName.c_str());
  ImGui::TextDisabled("%s", hint.c_str());
  ImGui::PopTextWrapPos();
}

void Main(const Section &section, bool developer) {
  const bool enter = FindField();
  const float hintHeight = ImGui::GetTextLineHeightWithSpacing() * 4.0f;
  if (find[0]) {
    Search(developer);
    ImGui::BeginChild("##results", {0.0f, -hintHeight});
    hintName.clear();
    hint.clear();
    Results(enter);
    ImGui::EndChild();
    HintArea();
    return;
  }
  searched.clear();

  ImGui::PushFont(TitleFont());
  ImGui::TextUnformatted(Title("sec_" + section.id).c_str());
  ImGui::PopFont();

  const int at = MenuState::FindTab(section, openTab[section.id], developer);
  Tabs(section, at, developer);
  ThinLine();

  ImGui::BeginChild("##body", {0.0f, -hintHeight});
  if (toTop) {
    ImGui::SetScrollY(0.0f);
    toTop = false;
  }
  hintName.clear();
  hint.clear();
  if (at < (int)section.tabs.size())
    Body(section.tabs[at], developer);
  ImGui::EndChild();
  HintArea();
}

} // namespace

void NewMenu::Draw() {
  Load();
  // a question left when the menu was closed is not asked again
  if (ImGui::GetFrameCount() > lastFrame + 1)
    CancelConfirm();
  lastFrame = ImGui::GetFrameCount();
  ExpireKeyCapture(lastFrame);

  const std::vector<Section> &layout = MenuLayout();
  if (layout.empty())
    return;
  const bool developer = DeveloperMode();
  const int at = MenuState::FindSection(layout, openSection, developer);
  if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_K, false))
    toFind = true;

  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const MenuState::Panel panel =
      MenuState::PanelRect(screen.x, screen.y, ImGui::GetFontSize(), SettingsMgr->iMenuSide == 1);
  ImGui::SetNextWindowPos({panel.x, panel.y});
  ImGui::SetNextWindowSize({panel.width, panel.height});
  ImGui::SetNextWindowBgAlpha(SettingsMgr->fMenuOpacity);
  const ImVec2 padding = ImGui::GetStyle().WindowPadding;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  // stays behind the other windows of the menu
  ImGui::Begin("FableMenu###newmenu", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);

  // the rail is a shade darker
  const ImVec2 corner = ImGui::GetWindowPos();
  ImGui::GetWindowDrawList()->AddRectFilled(corner, {corner.x + panel.rail, corner.y + panel.height},
                                            IM_COL32(0, 0, 0, 46), 12.0f, ImDrawFlags_RoundCornersLeft);
  ImGui::BeginChild("##rail", {panel.rail, 0.0f}, false,
                    ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoScrollbar);
  Rail(layout, at, developer);
  ImGui::EndChild();

  ImGui::SameLine(0.0f, 0.0f);
  ImGui::BeginChild("##main", {0.0f, 0.0f}, false,
                    ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoScrollbar |
                        ImGuiWindowFlags_NoScrollWithMouse);
  // the rail may have just opened another section
  Main(layout[MenuState::FindSection(layout, openSection, developer)], developer);
  ImGui::EndChild();

  ImGui::PopStyleVar();
  ImGui::End();
  ImGui::PopStyleVar(3);

  std::string moved;
  if (DrawMovedWindow(developer, moved))
    GoTo(moved);

  // once the slider or the field is let go
  if (!ImGui::IsAnyItemActive())
    SaveChangedSettings();
}

void NewMenu::Open(const std::string &section, int tab) {
  Load();
  openSection = section;
  openTab[section] = tab;
  find[0] = '\0';
  PageChanged();
  Save();
}

void NewMenu::Flash(const std::string &id) {
  const std::vector<Section> &layout = MenuLayout();
  if (layout.empty())
    return;
  const Section &section = layout[MenuState::FindSection(layout, openSection, DeveloperMode())];
  int tab = 0;
  std::string block;
  if (!MenuState::FindItem(section, id, tab, block))
    return;
  openTab[section.id] = tab;
  // open the block it is folded into
  for (const Block &each : section.tabs[tab].blocks)
    if (each.folded && each.title == block && !MenuState::IsOpen(toggled, block, true)) {
      toggled.insert(block);
      Save();
    }
  flashId = id;
  flashUntil = ImGui::GetTime() + 1.8;
  flashScroll = true;
}

bool NewMenu::Flashing(const std::string &id) { return id == flashId && flashScroll && ImGui::GetTime() <= flashUntil; }

const char *NewMenu::HoveredHint() { return hint.c_str(); }

const std::vector<std::string> &NewMenu::Pins() { return pins; }

bool NewMenu::IsPinned(const std::string &id) { return std::find(pins.begin(), pins.end(), id) != pins.end(); }

void NewMenu::PinOrUnpin(const std::string &id) {
  TogglePin(pins, id);
  SettingsMgr->sPins = JoinPins(pins);
  SettingsMgr->SavePins();
}

void NewMenu::SetHint(const std::string &name, const std::string &text) {
  hintName = name;
  hint = text;
}

void NewMenu::MarkRow(const std::string &id) {
  if (id != flashId || ImGui::GetTime() > flashUntil)
    return;
  ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                            ImGui::GetColorU32(ImGuiCol_HeaderActive, 0.35f), 4.0f);
  if (flashScroll) {
    ImGui::SetScrollHereY();
    flashScroll = false;
    toTop = false;
  }
}
