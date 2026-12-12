#include "NewMenu.h"
#include "FunctionRegistry.h"
#include "Layout.h"
#include "MenuState.h"
#include "Rows.h"
#include "Strings.h"
#include "sections/Sections.h"
#include "../menu/MenuCommon.h"

using namespace LayoutSpec;

namespace {

bool loaded = false;
std::string openSection;
std::map<std::string, int> openTab;
std::set<std::string> toggled;

std::string flashId;
double flashUntil = 0.0;
bool flashScroll = false;

std::string hint;
// the body starts from the top after a change of page
bool toTop = false;
int lastFrame = -1;

void Load() {
  if (loaded)
    return;
  loaded = true;
  RegisterHeroSection();
  RegisterSettingsSection();
  openSection = SettingsMgr->sOpenSection;
  toggled = MenuState::ParseList(SettingsMgr->sToggledBlocks);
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
  const std::string *group = nullptr;
  for (int i = 0; i < (int)layout.size(); i++) {
    const Section &section = layout[i];
    if (!MenuState::Shown(section.dev, developer))
      continue;
    if (group && *group != section.group)
      ImGui::Separator();
    group = &section.group;
    ImGui::PushID(section.id.c_str());
    if (ImGui::Selectable(Title("sec_" + section.id).c_str(), i == at) && i != at)
      NewMenu::Open(section.id, openTab[section.id]);
    ImGui::PopID();
  }

  // until every section is here
  ImGui::Separator();
  if (ImGui::Selectable(Title("old_window").c_str(), GetMenu().m_bOldWindow))
    GetMenu().m_bOldWindow = !GetMenu().m_bOldWindow;
}

void Tabs(const Section &section, int at, bool developer) {
  const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
  bool first = true;
  for (int i = 0; i < (int)section.tabs.size(); i++) {
    const Tab &tab = section.tabs[i];
    if (!MenuState::Shown(tab.dev, developer) || tab.title.empty())
      continue;
    const std::string &title = Title(tab.title);
    const float width = ImGui::CalcTextSize(title.c_str()).x;
    if (!first) {
      ImGui::SameLine();
      if (ImGui::GetCursorPosX() + width > right)
        ImGui::NewLine();
    }
    first = false;
    ImGui::PushID(i);
    if (ImGui::Selectable(title.c_str(), i == at, 0, {width, 0.0f}) && i != at) {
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
    ImGui::SetWindowFontScale(1.15f);
    ImGui::TextUnformatted(title.c_str());
    ImGui::SetWindowFontScale(1.0f);
    return true;
  }
  const bool open = MenuState::IsOpen(toggled, block.title, true);
  ImGui::SetNextItemOpen(open);
  const bool now = ImGui::CollapsingHeader(title.c_str());
  if (now != open) {
    if (!toggled.erase(block.title))
      toggled.insert(block.title);
    Save();
  }
  return now;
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
    ImGui::Separator();
    ImGui::PopID();
  }
  if (!drawn)
    NotMoved();
}

void Main(const Section &section, bool developer) {
  // the search is not here yet
  char find[2] = {};
  ImGui::BeginDisabled();
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputTextWithHint("##find", Title("search").c_str(), find, sizeof(find));
  ImGui::EndDisabled();

  ImGui::SetWindowFontScale(1.35f);
  ImGui::TextUnformatted(Title("sec_" + section.id).c_str());
  ImGui::SetWindowFontScale(1.0f);

  const int at = MenuState::FindTab(section, openTab[section.id], developer);
  Tabs(section, at, developer);
  ImGui::Separator();

  const float hintHeight = ImGui::GetTextLineHeightWithSpacing() * 4.0f;
  ImGui::BeginChild("##body", {0.0f, -hintHeight});
  if (toTop) {
    ImGui::SetScrollY(0.0f);
    toTop = false;
  }
  hint.clear();
  if (at < (int)section.tabs.size())
    Body(section.tabs[at], developer);
  ImGui::EndChild();

  ImGui::Separator();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", hint.c_str());
  ImGui::PopTextWrapPos();
}

} // namespace

void NewMenu::Draw() {
  Load();
  // a question left when the menu was closed is not asked again
  if (ImGui::GetFrameCount() > lastFrame + 1)
    CancelConfirm();
  lastFrame = ImGui::GetFrameCount();

  const std::vector<Section> &layout = MenuLayout();
  if (layout.empty())
    return;
  const bool developer = DeveloperMode();
  const int at = MenuState::FindSection(layout, openSection, developer);

  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const MenuState::Panel panel =
      MenuState::PanelRect(screen.x, screen.y, ImGui::GetFontSize(), SettingsMgr->iMenuSide == 1);
  ImGui::SetNextWindowPos({panel.x, panel.y});
  ImGui::SetNextWindowSize({panel.width, panel.height});
  ImGui::SetNextWindowBgAlpha(SettingsMgr->fMenuOpacity);
  const ImVec2 padding = ImGui::GetStyle().WindowPadding;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  // stays behind the other windows of the menu
  ImGui::Begin("FableMenu###newmenu", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);

  ImGui::BeginChild("##rail", {panel.rail, 0.0f}, false, ImGuiWindowFlags_AlwaysUseWindowPadding);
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
  ImGui::PopStyleVar();
}

void NewMenu::Open(const std::string &section, int tab) {
  Load();
  openSection = section;
  openTab[section] = tab;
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

const char *NewMenu::HoveredHint() { return hint.c_str(); }

void NewMenu::SetHint(const std::string &name, const std::string &text) {
  hint = text.empty() ? name : name + ". " + text;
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
