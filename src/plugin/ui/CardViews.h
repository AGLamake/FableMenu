#pragma once
#include "../menu/HeroParts.h"
#include "../menu/ThingActions.h"
#include <string>

// What the tabs of a card of the new menu show
namespace CardViews {

enum class Tab { Main, Behavior, Opinion, Things, Content, Position, Look, More };

// what one card keeps between frames
struct State {
  CThing *thing = nullptr;
  // false once the card has to go
  bool open = true;
  ThingActions::Look look;
  int model = 0;
  // waits for the answer to its question
  std::string brain;
  int deed = 0;
  // the value of the opinion slider being dragged
  int dragged = -1;
  float dragValue = 0;
  bool picking = false;
  // the list of doings of the character, and the one waiting to be turned off
  bool groupsOpen = false;
  int groupKey = 0;
  std::string groupCore;
  // the doing waiting to be added
  std::string doing;
  // the order being made up: what to do, how to walk there, and whether to walk at all
  int orderDeed = 0;
  int orderGait = 1;
  bool orderFocused = true;
  bool orderGo = false;
  // the folded settings of the animation and of the place
  bool more = false, moreOfPlace = false;
  AnimationOptions animation = {"ST_SNEAK", false, false, 0, false, 0, false, false, false};
  float inner = 1.0f, outer = 10.0f;
  float light[3] = {1.0f, 1.0f, 1.0f};
  // the text of the fields, kept while it is typed
  CThing *named = nullptr;
  char npcName[128] = {};
  // the group and its names as they were read
  int group = 0;
  std::string groupTitle, groupOwn;
  char title[128] = {}, ownName[128] = {};
};

void Draw(State &state, Tab tab, bool creature, bool building);

} // namespace CardViews
