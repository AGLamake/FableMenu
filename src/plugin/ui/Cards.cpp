#include "Cards.h"
#include "CardStack.h"
#include "MenuState.h"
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
  bool raise = false;
  bool focused = false;
  FableMenu::CreatureDataWindow creatureWindow;
  FableMenu::ObjectDataWindow objectWindow;
};

struct Tab {
  const char *title;
  CardPart part;
};

const Tab creatureTabs[] = {{"card_main", CardPart::Main},
                            {"card_behavior", CardPart::Behavior},
                            {"card_things", CardPart::Things},
                            {"card_look", CardPart::Look},
                            {"card_more", CardPart::More}};
const Tab itemTabs[] = {{"card_main", CardPart::Main},
                        {"card_content", CardPart::Content},
                        {"card_position", CardPart::Position},
                        {"card_look", CardPart::Look}};
const Tab buildingTabs[] = {{"card_main", CardPart::Main},
                            {"card_position", CardPart::Position},
                            {"card_look", CardPart::Look}};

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

const std::string &Name(CThing *thing, int kind) {
  if (kind == creature)
    return creatureNames.Get(thing, crt_dir, "Unknown").display;
  if (kind == building)
    return buildingNames.Get(thing, building_dir).display;
  return itemNames.Get(thing, object_dir).display;
}

void DropForgotten() {
  if (!forget)
    return;
  forget = false;
  stack.Clear();
  views.clear();
}

void Tabs(Card &card) {
  const Tab *tabs = card.kind == creature ? creatureTabs : card.kind == item ? itemTabs : buildingTabs;
  const int count = card.kind == creature ? IM_ARRAYSIZE(creatureTabs)
                    : card.kind == item   ? IM_ARRAYSIZE(itemTabs)
                                          : IM_ARRAYSIZE(buildingTabs);
  for (int i = 0; i < count; ++i) {
    const std::string &title = NewMenuText("NewMenu", tabs[i].title);
    if (i)
      SameLineIfFits(title);
    if (Chip(title.c_str(), card.tab == i))
      card.tab = i;
  }
  ImGui::Separator();

  View &view = views[card.key];
  const CardPart part = tabs[card.tab].part;
  if (card.kind == creature)
    DrawCreaturePart(view.creatureWindow, part);
  else
    DrawObjectPart(view.thing, view.objectWindow, part, card.kind == building);
}

// false when the card was closed
bool DrawCard(Card &card, float width, float maxHeight) {
  View &view = views[card.key];
  // marked on the mini-map while the card is open, collapsed or not
  MapMarks::Seen(view.thing);
  const std::string title = Name(view.thing, card.kind) + "###card" + std::to_string(card.key);

  ImGuiWindow *window = ImGui::FindWindowByName(title.c_str());
  if (window && GImGui->MovingWindow == window && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
    card.moved = true;
  if (!card.moved)
    ImGui::SetNextWindowPos({card.x, card.y});
  else if (window) {
    card.x = window->Pos.x;
    card.y = window->Pos.y;
  }
  const bool collapse = card.collapsed || card.squeezed;
  ImGui::SetNextWindowCollapsed(collapse);
  ImGui::SetNextWindowSizeConstraints({width, 0.0f}, {width, maxHeight});
  ImGui::SetNextWindowBgAlpha(SettingsMgr->fMenuOpacity);
  if (view.raise)
    ImGui::SetNextWindowFocus();
  view.raise = false;

  bool open = true;
  const bool expanded =
      ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
  CardFocused(view.thing, view.focused);
  // the arrow of the title or a double click on it
  const bool collapsed = ImGui::IsWindowCollapsed();
  if (collapsed != collapse) {
    if (collapsed)
      card.collapsed = true;
    else
      stack.Expand(card.key);
  }
  if (expanded) {
    Tabs(card);
    if (!ImGui::IsWindowAppearing())
      view.height = ImGui::GetWindowSize().y;
  }
  ImGui::End();
  // Kill closes the card of a creature itself
  return open && (card.kind != creature || view.creatureWindow.isOpen);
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
  view.creatureWindow.creature = thing;
  view.creatureWindow.isOpen = true;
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
  const MenuState::Panel panel = MenuState::PanelRect(screen.x, screen.y, font, SettingsMgr->iMenuSide == 1);
  const float margin = panel.y;
  const float width = (std::min)(font * 30.0f, screen.x * 0.45f);
  // at the right edge, or beside the panel if that is there
  const float right = (std::max)(width, SettingsMgr->iMenuSide == 1 ? panel.x - margin : screen.x - margin);
  const float top = margin, bottom = screen.y - margin;
  const float gap = ImGui::GetStyle().ItemSpacing.y;
  const float header = ImGui::GetFrameHeight() + gap;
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
}

void Cards::Forget() { forget = true; }
