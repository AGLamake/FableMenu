#include "Cards.h"
#include "CardRows.h"
#include "CardStack.h"
#include "CardViews.h"
#include "Rows.h"
#include "MenuState.h"
#include "NameHint.h"
#include "Strings.h"
#include "Widgets.h"
#include "../MapMarks.h"
#include "../menu/DefNames.h"
#include "../menu/MenuCommon.h"
#include "../../gui/imgui/imgui_internal.h"
#include <cstring>
#include <map>

namespace {

enum Kind { creature, item, building };

struct View {
  CThing *thing = nullptr;
  int type = 0;
  // of the whole card, 0 until it was drawn
  float height = 0;
  // of what the tab draws, for the size of the part that scrolls
  float content = 0;
  int shownTab = -1;
  bool raise = false;
  bool focused = false;
  CardViews::State state;
};

struct Tab {
  const char *title;
  CardViews::Tab part;
};

const Tab creatureTabs[] = {{"card_main", CardViews::Tab::Main},
                            {"card_behavior", CardViews::Tab::Behavior},
                            {"card_opinion", CardViews::Tab::Opinion},
                            {"card_things", CardViews::Tab::Things},
                            {"card_look", CardViews::Tab::Look},
                            {"card_more", CardViews::Tab::More}};
const Tab itemTabs[] = {{"card_main", CardViews::Tab::Main},
                        {"card_content", CardViews::Tab::Content},
                        {"card_position", CardViews::Tab::Position},
                        {"card_look", CardViews::Tab::Look}};
const Tab buildingTabs[] = {{"card_main", CardViews::Tab::Main},
                            {"card_position", CardViews::Tab::Position},
                            {"card_look", CardViews::Tab::Look}};

CardStack stack;
std::map<unsigned long long, View> views;
DefNameCache creatureNames, itemNames, buildingNames;
bool forget = false;

unsigned long long Uid(const CThing *thing) {
  unsigned long long uid;
  memcpy(&uid, reinterpret_cast<const char *>(thing) + 0x18, sizeof(uid));
  return uid;
}

// the game reuses addresses, so the uid is compared too
bool Alive(const Card &card) {
  const View &view = views[card.key];
  if (!RegionThing(view.thing, view.type) || Uid(view.thing) != card.key)
    return false;
  return card.kind != creature || !IsDeadOrBody(view.thing);
}

const DefName &Def(CThing *thing, int kind) {
  if (kind == creature)
    return creatureNames.Get(thing, crt_dir, "Unknown");
  if (kind == building)
    return buildingNames.Get(thing, building_dir);
  return itemNames.Get(thing, object_dir);
}

void DropForgotten() {
  if (!forget)
    return;
  forget = false;
  stack.Clear();
  views.clear();
}

const Tab *TabsOf(const Card &card, int &count) {
  count = card.kind == creature ? IM_ARRAYSIZE(creatureTabs)
          : card.kind == item   ? IM_ARRAYSIZE(itemTabs)
                                : IM_ARRAYSIZE(buildingTabs);
  return card.kind == creature ? creatureTabs : card.kind == item ? itemTabs : buildingTabs;
}

float Pad() { return ImGui::GetFontSize(); }

// an arrow that folds the card, its name and the cross. False when the card was closed
bool Header(Card &card, const DefName &def, bool folded) {
  const std::string &name = def.display;
  ImFont *font = TitleFont();
  const float side = font->FontSize, left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList *list = ImGui::GetWindowDrawList();

  const bool fold = ImGui::InvisibleButton("##fold", {side * 0.8f, side});
  const ImU32 arrow = ImGui::GetColorU32(ImGui::IsItemHovered() ? ThemeColor::text : ThemeColor::muted);
  const float arm = side * 0.2f;
  const ImVec2 mid = {at.x + side * 0.3f, at.y + side / 2};
  if (folded)
    list->AddTriangleFilled({mid.x - arm / 2, mid.y - arm}, {mid.x + arm, mid.y}, {mid.x - arm / 2, mid.y + arm},
                            arrow);
  else
    list->AddTriangleFilled({mid.x - arm, mid.y - arm / 2}, {mid.x + arm, mid.y - arm / 2}, {mid.x, mid.y + arm},
                            arrow);

  ImGui::SameLine(0.0f, 0.0f);
  ImGui::PushFont(font);
  ImGui::PushTextWrapPos(left + width - side * 1.3f);
  ImGui::TextUnformatted(name.c_str());
  ImGui::PopTextWrapPos();
  ImGui::PopFont();
  NameHint::Show(NameHint::Quoted(def.internal), def.display);
  const bool twice = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
  const float below = ImGui::GetCursorPosY();

  ImGui::SameLine();
  ImGui::SetCursorPosX(left + width - side);
  const ImVec2 cross = ImGui::GetCursorScreenPos();
  const bool close = ImGui::InvisibleButton("##close", {side, side});
  const ImU32 ink = ImGui::GetColorU32(ImGui::IsItemHovered() ? ThemeColor::text : ThemeColor::muted);
  const ImVec2 centre = {cross.x + side / 2, cross.y + side / 2};
  const float reach = side * 0.2f;
  list->AddLine({centre.x - reach, centre.y - reach}, {centre.x + reach, centre.y + reach}, ink, 1.6f);
  list->AddLine({centre.x - reach, centre.y + reach}, {centre.x + reach, centre.y - reach}, ink, 1.6f);
  ImGui::SetCursorPosY((std::max)(below, ImGui::GetCursorPosY()));

  if (fold || twice) {
    if (folded)
      stack.Expand(card.key);
    else
      card.collapsed = true;
  }
  return !close;
}

// the names side by side, the chosen one is underlined
void TabRow(Card &card) {
  int count = 0;
  const Tab *tabs = TabsOf(card, count);
  const float font = ImGui::GetFontSize();
  const float gap = 3.0f;
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
  for (int i = 0; i < count; ++i) {
    const std::string &title = NewMenuText("NewMenu", tabs[i].title);
    const ImVec2 text = ImGui::CalcTextSize(title.c_str());
    const ImVec2 size = {text.x + font * 0.75f, text.y + font * 0.9f};
    if (i)
      FlowNext(size.x);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##tab", size))
      card.tab = i;
    ImGui::PopID();
    const bool current = card.tab == i;
    ImGui::GetWindowDrawList()->AddText(
        {at.x + font * 0.375f, at.y + font * 0.45f},
        ImGui::GetColorU32(current || ImGui::IsItemHovered() ? ThemeColor::text : ThemeColor::muted),
        title.c_str());
    if (current)
      ImGui::GetWindowDrawList()->AddRectFilled({at.x, at.y + size.y - 2.0f}, {at.x + size.x, at.y + size.y},
                                                ImGui::GetColorU32(AccentColor()));
  }
  ImGui::PopStyleVar();
}

// what the control under the mouse does
void HintLine() {
  const float from = ImGui::GetCursorPosY();
  ImGui::PushTextWrapPos(0.0f);
  if (CardRows::HintText().empty()) {
    ImGui::TextDisabled("%s", NewMenuText("NewMenu", "card_hint").c_str());
  } else {
    ImGui::TextUnformatted(CardRows::HintName().c_str());
    ImGui::TextDisabled("%s", CardRows::HintText().c_str());
  }
  ImGui::PopTextWrapPos();
  // the card does not jump as the hints change
  const float least = ImGui::GetTextLineHeightWithSpacing() * 3.0f;
  if (ImGui::GetCursorPosY() - from < least) {
    ImGui::SetCursorPosY(from + least);
    ImGui::Dummy({0.0f, 0.0f});
  }
}

// the line across the whole card
void Separator(ImGuiWindow *window) {
  const float y = ImGui::GetCursorScreenPos().y;
  ImGui::GetWindowDrawList()->AddLine({window->Pos.x, y}, {window->Pos.x + window->Size.x, y},
                                      ImGui::GetColorU32(ThemeColor::line));
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1.0f);
}

void Body(Card &card, View &view, float room) {
  int count = 0;
  const Tab *tabs = TabsOf(card, count);
  card.tab = (std::max)(0, (std::min)(card.tab, count - 1));
  const bool changed = view.shownTab != card.tab;
  if (changed) {
    // a question of the old tab is not asked again, a new card has none
    if (view.shownTab >= 0)
      CancelConfirm();
    view.shownTab = card.tab;
    view.content = 0;
    view.state.more = view.state.moreOfPlace = view.state.picking = false;
  }
  const float pad = Pad();
  const float wanted = view.content > 0 ? view.content : pad * 22.0f;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {pad, pad * 0.3f});
  ImGui::BeginChild("##body", {ImGui::GetWindowWidth(), (std::max)((std::min)(wanted, room), pad * 4.0f)}, false,
                    ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoBackground);
  if (changed)
    ImGui::SetScrollY(0.0f);
  CardRows::Begin(view.thing);
  CardViews::Draw(view.state, tabs[card.tab].part, card.kind == creature, card.kind == building);
  view.content = ImGui::GetCursorPosY() + pad * 0.6f;
  ImGui::EndChild();
  ImGui::PopStyleVar();
}

// a strip along the edge away from the screen side, the width is the same for all cards
void WidthGrip(ImGuiWindow *window, bool leftEdge, float minWidth, float maxWidth) {
  // lies in the padding, which the clip rect of the window leaves out, so it is not an item
  const float strip = 10.0f;
  const ImVec2 from = window->Pos, to = {window->Pos.x + window->Size.x, window->Pos.y + window->Size.y};
  const ImRect bar = leftEdge ? ImRect(from.x, from.y, from.x + strip, to.y) : ImRect(to.x - strip, from.y, to.x, to.y);
  const ImGuiID id = window->GetID("##width");
  ImGuiContext &g = *GImGui;
  const bool over = g.HoveredWindow && g.HoveredWindow->RootWindow == window && g.HoveredId == 0 &&
                    bar.Contains(ImGui::GetIO().MousePos);
  if (over && g.ActiveId == 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    ImGui::SetActiveID(id, window);
  const bool held = g.ActiveId == id;
  if (held) {
    // not an item, so nothing else keeps the id alive and ImGui drops it on the next frame
    ImGui::KeepAliveID(id);
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
      const float delta = ImGui::GetIO().MouseDelta.x * (leftEdge ? -1.0f : 1.0f);
      const float now = window->Size.x + delta;
      SettingsMgr->fCardWidth = (std::max)(minWidth, (std::min)(now, maxWidth)) / ImGui::GetFontSize();
    } else {
      ImGui::ClearActiveID();
      SettingsMgr->SaveMenuState();
    }
  }
  if (over || held) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    const float x = leftEdge ? from.x + 1.0f : to.x - 2.0f;
    window->DrawList->AddRectFilled({x, from.y + 12.0f}, {x + 1.0f, to.y - 12.0f}, ImGui::GetColorU32(AccentColor()));
  }
}

// false when the card was closed
bool DrawCard(Card &card, float width, float maxHeight) {
  View &view = views[card.key];
  // marked on the mini-map while the card is open, collapsed or not
  MapMarks::Seen(view.thing);
  const std::string title = "###card" + std::to_string(card.key);

  ImGuiWindow *window = ImGui::FindWindowByName(title.c_str());
  if (window && GImGui->MovingWindow && GImGui->MovingWindow->RootWindow == window &&
      ImGui::IsMouseDragging(ImGuiMouseButton_Left))
    card.moved = true;
  if (!card.moved)
    ImGui::SetNextWindowPos({card.x, card.y});
  else if (window) {
    card.x = window->Pos.x;
    card.y = window->Pos.y;
  }
  const bool folded = card.collapsed || card.squeezed;
  ImGui::SetNextWindowSizeConstraints({width, 0.0f}, {width, maxHeight});
  ImGui::SetNextWindowBgAlpha(SettingsMgr->fMenuOpacity);
  if (view.raise)
    ImGui::SetNextWindowFocus();
  view.raise = false;

  const float pad = Pad();
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {pad, pad * 0.75f});
  ImGui::Begin(title.c_str(), nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
  window = ImGui::GetCurrentWindow();
  CardFocused(view.thing, view.focused);
  bool open = Header(card, Def(view.thing, card.kind), folded);
  if (!folded) {
    TabRow(card);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);
    Separator(window);
    // the header, the hint and their lines keep their place, the tab scrolls between them
    const float top = ImGui::GetCursorPosY();
    const float hint = ImGui::GetTextLineHeightWithSpacing() * 3.0f + pad * 1.5f;
    ImGui::SetCursorPosX(0.0f);
    Body(card, view, maxHeight - top - hint);
    Separator(window);
    HintLine();
    if (!ImGui::IsWindowAppearing())
      view.height = ImGui::GetWindowSize().y;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  WidthGrip(window, !card.moved, ImGui::GetFontSize() * 16.0f, screen.x * 0.6f);
  ImGui::End();
  ImGui::PopStyleVar(3);
  // Kill closes the card of a creature itself
  return open && view.state.open;
}

} // namespace

void Cards::Open(CThing *thing, int type) {
  // a building from the object list is in its own list
  for (int other : {1, 3, 5})
    if (RegionThing(thing, other))
      type = other;
  if (!RegionThing(thing, type))
    return;
  DropForgotten();
  const unsigned long long key = Uid(thing);
  stack.Open(key, type == 1 ? creature : type == 3 ? building : item);
  View &view = views[key];
  view.thing = thing;
  view.type = type;
  view.raise = true;
  view.state.thing = thing;
  view.state.open = true;
}

void Cards::Draw() {
  DropForgotten();
  stack.Prune(Alive);
  for (auto it = views.begin(); it != views.end();) {
    if (stack.Find(it->first))
      ++it;
    else
      it = views.erase(it);
  }
  if (views.empty())
    return;

  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float font = ImGui::GetFontSize();
  const MenuState::Panel panel =
      MenuState::PanelRect(screen.x, screen.y, font, SettingsMgr->iMenuSide == 1, SettingsMgr->fPanel);
  const float margin = MenuState::PanelMargin(screen.x, font);
  const float width = (std::max)((std::min)(font * SettingsMgr->fCardWidth, screen.x * 0.6f), font * 16.0f);
  // at the right edge, or beside the panel if that is there
  const float right = (std::max)(width, panel.x + panel.width / 2 > screen.x / 2 ? panel.x - margin : screen.x - margin);
  const float gap = ImGui::GetStyle().ItemSpacing.y;
  // the button over the column, the cards start below it
  const float buttonHeight = ImGui::GetFrameHeight();
  const float top = margin + buttonHeight + gap, bottom = screen.y - margin;

  ImGui::SetNextWindowPos({right - width, margin});
  ImGui::SetNextWindowSize({width, buttonHeight});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("###cardsall", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
  const bool closeAll =
      StyledButton(NewMenuText("NewMenu", "card_close_all").c_str(), ButtonLook::Plain, {width, buttonHeight});
  ImGui::End();
  ImGui::PopStyleVar();
  // a card folded to its name
  const float header = TitleFont()->FontSize + font * 1.5f + gap;
  stack.Layout(right, top, bottom, width, header, [&](const Card &card) {
    const float height = views[card.key].height;
    return (height > 0 ? height : font * 22.0f) + gap;
  });

  std::vector<unsigned long long> keys;
  int column = 0;
  for (const Card &card : stack.Cards()) {
    keys.push_back(card.key);
    column += !card.moved;
  }
  // what is left for one card when all the others are cut to their headers
  const float room = (std::max)(bottom - top - header * (std::max)(column - 1, 0), header * 8.0f);
  for (unsigned long long key : keys) {
    Card *card = stack.Find(key);
    if (card && !DrawCard(*card, width, card->moved ? bottom - top : room))
      stack.Close(key);
  }
  // the same as each cross, and the question that may wait for one of them goes too
  if (closeAll) {
    CancelConfirm();
    for (unsigned long long key : keys)
      stack.Close(key);
  }
}

void Cards::Forget() { forget = true; }
