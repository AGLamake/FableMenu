#include "NewMenu.h"
#include <memory>
#include "FunctionRegistry.h"
#include "Layout.h"
#include "MenuSearch.h"
#include "MenuState.h"
#include "Changes.h"
#include "MovedWindow.h"
#include "PersistRule.h"
#include "PinList.h"
#include "RecentList.h"
#include "Rows.h"
#include "Strings.h"
#include "Theme.h"
#include "Themes.h"
#include "Widgets.h"
#include "sections/Sections.h"
#include "../menu/MenuCommon.h"
#include "../menu/SearchList.h"

using namespace LayoutSpec;

namespace {

bool loaded = false;
std::string openSection;
std::map<std::string, int> openTab;
std::set<std::string> toggled;
std::vector<std::string> pins;
std::vector<std::string> recent;
// more than Home shows, the pinned ones are left out there
constexpr size_t recentKept = 16;

char find[128] = {};
// Ctrl+K was pressed
bool toFind = false;
// what the results below were found for
std::string searched;
std::string searchedLang;
bool searchedDeveloper = false;
// where the line of the search field is in the main part
float findLine = 0.0f;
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

// the panel being moved or resized with the mouse
bool dragging = false;
int dragEdges = 0;
ImVec2 dragFrom;
MenuState::Panel dragStart;

void Load() {
  if (loaded)
    return;
  loaded = true;
  RegisterHomeSection();
  RegisterHeroSection();
  RegisterSettingsSection();
  RegisterItemsSection();
  RegisterScriptsSection();
  RegisterWorldSection();
  RegisterTravelSection();
  RegisterCameraSection();
  RegisterQuestSection();
  RegisterMakeSection();
  RegisterSoundSection();
  RegisterNamesSection();
  RegisterNearSection();
  RegisterVillageSection();
  openSection = SettingsMgr->sOpenSection;
  toggled = MenuState::ParseList(SettingsMgr->sToggledBlocks);
  const auto known = [](const std::string &id) {
    MenuState::Place place;
    return MenuState::FindPlace(MenuLayout(), id, place);
  };
  pins = ParsePins(SettingsMgr->sPins, known);
  recent = ParsePins(SettingsMgr->sRecent, known);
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
  bool atBottom = false;
  if (const Themes::Picture logo = Themes::Logo()) {
    // as wide as the rail, but no taller than a few rows
    const float scale = (std::min)(ImGui::GetContentRegionAvail().x / logo.width,
                                   ImGui::GetFontSize() * 4.0f / logo.height);
    ImGui::Image((ImTextureID)logo.texture, {logo.width * scale, logo.height * scale});
    ImGui::Spacing();
  }
  for (int i = 0; i < (int)layout.size(); i++) {
    const Section &section = layout[i];
    if (!MenuState::Shown(section.dev, developer))
      continue;
    if (group && *group != section.group) {
      // the scripts and the settings stand at the very bottom, with the way to the old menu
      if (!atBottom && (section.group == "lua" || section.group == "set")) {
        atBottom = true;
        int rows = 1;
        for (int j = i; j < (int)layout.size(); j++)
          if (MenuState::Shown(layout[j].dev, developer))
            rows++;
        const float below = rows * (ImGui::GetFontSize() * 2.0f + ImGui::GetStyle().ItemSpacing.y * 4.0f);
        const float free = ImGui::GetContentRegionAvail().y - below;
        if (free > 0.0f)
          ImGui::SetCursorPosY(ImGui::GetCursorPosY() + free);
      }
      ThinLine();
    }
    group = &section.group;
    ImGui::PushID(section.id.c_str());
    // a section opens on its own page
    if (RailItem("##item", section.icon.c_str(), Title("sec_" + section.id).c_str(), i == at, narrow) &&
        (i != at || openTab[section.id] || find[0]))
      NewMenu::Open(section.id);
    ImGui::PopID();
  }

  ThinLine();
  if (RailItem("##old", "window", Title("old_window").c_str(), false, narrow))
    GetMenu().SetOldMenu(true);
  ImGui::PopStyleVar();
}

void OpenPage(const Section &section, int at) {
  openTab[section.id] = at;
  PageChanged();
}

// The title of the page, over it the way here, beside it the way back
void Header(const Section &section, int at) {
  const std::vector<int> path = MenuState::PagePath(section, at);
  if (!path.empty()) {
    if (CrumbLink(Title("sec_" + section.id).c_str()))
      OpenPage(section, 0);
    for (size_t i = 0; i + 1 < path.size(); i++) {
      ImGui::SameLine(0.0f, 6.0f);
      ImGui::TextDisabled("\xE2\x80\xBA");
      ImGui::SameLine(0.0f, 6.0f);
      ImGui::PushID((int)i);
      if (CrumbLink(Title(section.tabs[path[i]].title).c_str()))
        OpenPage(section, path[i]);
      ImGui::PopID();
    }
  }

  ImGui::PushFont(TitleFont());
  if (!path.empty()) {
    if (BackButton())
      OpenPage(section, (std::max)(section.tabs[at].parent, 0));
    ImGui::SameLine(0.0f, 9.0f);
  }
  ImGui::TextUnformatted(Title(path.empty() ? "sec_" + section.id : section.tabs[at].title).c_str());
  ImGui::PopFont();
}

// The pages opened from this one, a row each
void Pages(const Section &section, const std::vector<int> &pages) {
  for (const int i : pages) {
    ImGui::PushID(i);
    if (PageRow(Title(section.tabs[i].title).c_str()))
      OpenPage(section, i);
    ImGui::PopID();
  }
  if (!pages.empty())
    ImGui::Spacing();
}

// The title of a block, a header that folds it. The folded ones of the layout
// start closed. False if the block is closed
bool BlockTitle(const Block &block) {
  if (block.title.empty())
    return true;
  const std::string &title = Title(block.title);
  const bool open = MenuState::IsOpen(toggled, block.title, block.folded);
  if (!FoldHeader(title.c_str(), open))
    return open;
  if (!toggled.erase(block.title))
    toggled.insert(block.title);
  Save();
  return !open;
}

void Items(const std::vector<const Item *> &items) {
  // buttons that follow each other share their lines
  std::vector<const MenuFunction *> buttons;
  const auto flush = [&buttons] {
    DrawButtons(buttons);
    buttons.clear();
  };
  for (const Item *item : items) {
    const MenuFunction *fn = FindFunction(item->id);
    if (!fn)
      continue;
    if (!item->special && fn->kind == FnKind::Button) {
      buttons.push_back(fn);
      continue;
    }
    flush();
    if (!item->special) {
      DrawRow(*fn);
      continue;
    }
    ImGui::PushID(item->id.c_str());
    // a special block reads the world while it draws
    if (IsAvailable(fn->flags, InGame(), DeveloperMode())) {
      if (PersistRule::Among(item->id, PersistRule::savedBlocks))
        ImGui::TextDisabled("%s", Title("mark_save").c_str());
      fn->draw(item->arg);
    }
    else
      ImGui::TextDisabled("%s", Title("needs_game").c_str());
    NewMenu::MarkRow(item->id);
    ImGui::PopID();
  }
  flush();
}

void Body(const Tab &tab, bool developer, bool hasPages) {
  bool drawn = hasPages;
  for (size_t i = 0; i < tab.blocks.size(); i++) {
    const Block &block = tab.blocks[i];
    std::vector<const Item *> items = MenuState::ShownItems(block, developer);
    // the spell the game's window does not have stands with the hidden entries
    if (HideCrashing())
      items.erase(std::remove_if(items.begin(), items.end(),
                                 [](const Item *item) { return item->id == "~spells" && item->arg == "other"; }),
                  items.end());
    bool moved = false;
    for (const Item *item : items)
      moved = moved || FindFunction(item->id);
    // a titled block shows where its functions will be
    if (items.empty() || (!moved && block.title.empty()))
      continue;
    drawn = true;
    ImGui::PushID((int)i);
    {
      // a titled block stands in a frame of its own
      std::unique_ptr<Panel> frame(block.title.empty() ? nullptr : new Panel);
      if (BlockTitle(block)) {
        if (moved)
          Items(items);
        else
          NotMoved();
      }
    }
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
    const auto lower = [](const std::string &text) { return ToLowerUTF8(text.c_str()); };
    entries.push_back({id, lower(name), lower(NewMenuText("Functions", id + "_hint")), path, dev,
                       {{lower(EnglishFunctionText(id)), lower(EnglishFunctionText(id + "_hint"))}}});
  };
  for (const Section &section : MenuLayout())
    for (int i = 0; i < (int)section.tabs.size(); i++) {
      const Tab &tab = section.tabs[i];
      const std::string path = NewMenu::PathOf(section, i);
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
    NewMenu::GoTo(chosen);
}

// The search field; true on Enter
bool FindField() {
  if (toFind) {
    ImGui::SetWindowFocus();
    ImGui::SetKeyboardFocusHere();
    toFind = false;
  }
  // the cross of the menu stands at the right end of this line
  findLine = ImGui::GetCursorPosY();
  ImGui::SetNextItemWidth(-(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x));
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

// The cross in the corner closes the menu like its key does
void CloseButton() {
  const ImGuiStyle &style = ImGui::GetStyle();
  const float side = ImGui::GetFrameHeight();
  ImGui::SetCursorPos({ImGui::GetWindowWidth() - side - style.WindowPadding.x, findLine});
  if (StyledButton("X", ButtonLook::Small, {side, side}))
    GetMenu().OnActivate();
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", NewMenuText("NewMenu", "close_menu").c_str());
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

  const int at = MenuState::FindTab(section, openTab[section.id], developer);
  Header(section, at);
  ThinLine();

  ImGui::BeginChild("##body", {0.0f, -hintHeight});
  if (toTop) {
    ImGui::SetScrollY(0.0f);
    toTop = false;
  }
  hintName.clear();
  hint.clear();
  // the header may have just opened another page: it is drawn next frame
  if (at < (int)section.tabs.size()) {
    const std::vector<int> pages = MenuState::ChildPages(section, at, developer);
    Pages(section, pages);
    Body(section.tabs[at], developer, !pages.empty());
    PageDone();
  }
  ImGui::EndChild();
  HintArea();
}

// keeps the panel where the mouse takes it
void Drag(const ImVec2 &screen) {
  if (!dragging)
    return;
  if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    dragging = false;
    SettingsChanged();
    return;
  }
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  const float dx = mouse.x - dragFrom.x, dy = mouse.y - dragFrom.y;
  // a plain click leaves it at its standard place
  if (dx == 0.0f && dy == 0.0f)
    return;
  const float font = ImGui::GetFontSize();
  MenuState::KeepPanel(MenuState::Dragged(dragStart, dragEdges, dx, dy, screen.x, screen.y, font), screen.x, screen.y,
                       font, SettingsMgr->fPanel, SettingsMgr->iMenuSide);
}

// inside the window of the panel: an empty spot moves it, an edge resizes it
void Grab(const MenuState::Panel &panel) {
  if (!dragging && !ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
    return;
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  const int edges =
      dragging ? dragEdges : MenuState::EdgesAt(panel, mouse.x, mouse.y, ImGui::GetFontSize() * 0.4f);
  const bool across = edges & (MenuState::EdgeLeft | MenuState::EdgeRight);
  const bool along = edges & (MenuState::EdgeTop | MenuState::EdgeBottom);
  if (across && along)
    ImGui::SetMouseCursor(!(edges & MenuState::EdgeLeft) == !(edges & MenuState::EdgeTop) ? ImGuiMouseCursor_ResizeNWSE
                                                                                         : ImGuiMouseCursor_ResizeNESW);
  else if (across)
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
  else if (along)
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
  ImDrawList *list = ImGui::GetForegroundDrawList();
  const ImVec2 min = {panel.x, panel.y}, max = {panel.x + panel.width, panel.y + panel.height};
  const ImU32 color = ImGui::GetColorU32(ImGuiCol_CheckMark);
  if (edges & MenuState::EdgeLeft)
    list->AddLine(min, {min.x, max.y}, color, 3.0f);
  if (edges & MenuState::EdgeRight)
    list->AddLine({max.x, min.y}, max, color, 3.0f);
  if (edges & MenuState::EdgeTop)
    list->AddLine(min, {max.x, min.y}, color, 3.0f);
  if (edges & MenuState::EdgeBottom)
    list->AddLine({min.x, max.y}, max, color, 3.0f);
  if (dragging || !ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsAnyItemHovered() ||
      ImGui::IsAnyItemActive())
    return;
  dragging = true;
  dragEdges = edges;
  dragFrom = mouse;
  dragStart = panel;
}

} // namespace

std::string NewMenu::PathOf(const Section &section, int tab) {
  std::string path = Title("sec_" + section.id);
  for (const int i : MenuState::PagePath(section, tab))
    path += " \xE2\x80\xBA " + Title(section.tabs[i].title);
  return path;
}

void NewMenu::OpenPage(const std::string &section, const std::string &page) {
  for (const Section &each : MenuLayout())
    if (each.id == section)
      Open(section, MenuState::FindPage(each, page));
}

void NewMenu::Register() { Load(); }

void NewMenu::Draw() {
  Load();
  // a question left when the menu was closed is not asked again
  if (ImGui::GetFrameCount() > lastFrame + 1)
    CancelConfirm(), dragging = false;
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
  Drag(screen);
  const MenuState::Panel panel = MenuState::PanelRect(screen.x, screen.y, ImGui::GetFontSize(),
                                                      SettingsMgr->iMenuSide == 1, SettingsMgr->fPanel);
  ImGui::SetNextWindowPos({panel.x, panel.y});
  ImGui::SetNextWindowSize({panel.width, panel.height});
  ImGui::SetNextWindowBgAlpha(SettingsMgr->fMenuOpacity);
  const ImVec2 padding = ImGui::GetStyle().WindowPadding;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Themes::Current().size[ThemeSpec::panelRounding]);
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
                                            IM_COL32(0, 0, 0, 46),
                                            Themes::Current().size[ThemeSpec::panelRounding],
                                            ImDrawFlags_RoundCornersLeft);
  ImGui::BeginChild("##rail", {panel.rail, 0.0f}, false,
                    ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoScrollbar);
  Rail(layout, at, developer);
  ImGui::EndChild();

  ImGui::SameLine(0.0f, 0.0f);
  ImGui::BeginChild("##main", {0.0f, 0.0f}, false,
                    ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoScrollbar |
                        ImGuiWindowFlags_NoScrollWithMouse);
  if (const Themes::Picture banner = Themes::Header()) {
    // fills its strip, what does not fit is cut off at the sides or above and below
    const ImVec2 room = {ImGui::GetContentRegionAvail().x,
                         Themes::Current().size[ThemeSpec::headerHeight] * SettingsMgr->fMenuScale};
    const float scale = (std::max)(room.x / banner.width, room.y / banner.height);
    const ImVec2 part = {room.x / (banner.width * scale), room.y / (banner.height * scale)};
    ImGui::Image((ImTextureID)banner.texture, room, {(1 - part.x) / 2, (1 - part.y) / 2},
                 {(1 + part.x) / 2, (1 + part.y) / 2});
  }
  // the rail may have just opened another section
  Main(layout[MenuState::FindSection(layout, openSection, developer)], developer);
  CloseButton();
  ImGui::EndChild();

  Grab(panel);
  ImGui::PopStyleVar();
  ImGui::End();
  ImGui::PopStyleVar(3);

  std::string moved;
  if (DrawMovedWindow(developer, moved))
    NewMenu::GoTo(moved);
  DrawChangesWindow();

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
    if (!block.empty() && each.title == block && !MenuState::IsOpen(toggled, block, each.folded)) {
      if (!toggled.erase(block))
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

const std::vector<std::string> &NewMenu::Recent() { return recent; }

void NewMenu::Used(const std::string &id) {
  MenuState::Place place;
  // a slider comes here every frame it is dragged, saved only when the order changes
  if (!MenuState::FindPlace(MenuLayout(), id, place) || !PushRecent(recent, id, recentKept))
    return;
  SettingsMgr->sRecent = JoinPins(recent);
  SettingsMgr->SaveRecent();
}

void NewMenu::GoTo(const std::string &id) {
  MenuState::Place place;
  if (!MenuState::FindPlace(MenuLayout(), id, place))
    return;
  Open(MenuLayout()[place.section].id, place.tab);
  Flash(id);
}

void NewMenu::SetHint(const std::string &name, const std::string &text) {
  hintName = name;
  hint = text;
}

void NewMenu::SetHintOnHover(const std::string &name, const std::string &text) {
  if (ImGui::IsItemHovered() || (ImGui::GetIO().NavVisible && ImGui::IsItemFocused()))
    SetHint(name, text);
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
