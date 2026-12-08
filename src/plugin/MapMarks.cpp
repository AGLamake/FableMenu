#include "MapMarks.h"

#include "GameFlow.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <mutex>
#include <vector>

namespace MapMarks {
namespace {

constexpr const char *graphicName = "HUD_ORB_RED_SMALL";
// updates without the card before its mark goes
constexpr int forgetAfter = 30;

struct Mark {
  // game weak pointer: reads back null once the thing is gone
  CIntelligentPointer *thing = nullptr;
  bool pinned = false;
  bool onMap = false;
  int unseen = forgetAfter;
};

std::vector<Mark> marks;
std::mutex mutex;

CThing *Target(const Mark &mark) { return mark.thing ? **mark.thing : nullptr; }

Mark &Find(CThing *thing) {
  Mark *free = nullptr;
  for (Mark &mark : marks) {
    if (Target(mark) == thing)
      return mark;
    if (!Target(mark))
      free = &mark;
  }
  if (!free) {
    marks.push_back({});
    free = &marks.back();
  }
  if (!free->thing)
    free->thing = new CIntelligentPointer(thing);
  else
    free->thing->Set(thing);
  free->pinned = false;
  free->onMap = false;
  free->unseen = forgetAfter;
  return *free;
}

CMiniMap *MiniMap() {
  CHUD *hud = GetHud();
  return hud ? hud->GetMiniMap() : nullptr;
}

// Removing takes every mark of a thing, so one the game has marked itself is
// left alone
bool HasMarker(CMiniMap *miniMap, CThing *thing) {
  struct Node {
    Node *next;
    Node *prev;
  };
  Node *head = *reinterpret_cast<Node **>(reinterpret_cast<char *>(miniMap) + 0x20);
  if (!head)
    return true;
  int count = 0;
  for (Node *node = head->next; node && node != head && count < 1000; node = node->next, ++count) {
    if (CallMethodAndReturn<CThing *, 0xA01B50, void *>(reinterpret_cast<char *>(node) + 8) == thing)
      return true;
  }
  return false;
}

bool CodeMatches() {
  // CMiniMap::AddMarker and RemoveMarker
  static const bool matches =
      Memory::MemEquals(0x82A890, {0x8B, 0x44, 0x24, 0x08, 0x83, 0xEC, 0x10, 0x85}) &&
      Memory::MemEquals(0x82A380, {0x83, 0xC1, 0x20, 0xE9});
  return matches;
}

void Take(Mark &mark) {
  CMiniMap *miniMap = MiniMap();
  if (mark.onMap && miniMap && Target(mark))
    miniMap->RemoveMarker(Target(mark));
  mark.onMap = false;
}

// the marks stay out of savegames and come back on the next update
void BeforeSave() {
  std::lock_guard<std::mutex> lock(mutex);
  for (Mark &mark : marks)
    Take(mark);
}

void Forget() {
  for (Mark &mark : marks) {
    if (mark.thing)
      mark.thing->Set(nullptr);
    mark.onMap = false;
  }
}

} // namespace

void Seen(CThing *thing) {
  if (!thing)
    return;
  std::lock_guard<std::mutex> lock(mutex);
  Find(thing).unseen = 0;
}

bool Pinned(CThing *thing) {
  std::lock_guard<std::mutex> lock(mutex);
  for (const Mark &mark : marks) {
    if (Target(mark) == thing)
      return mark.pinned;
  }
  return false;
}

void Pin(CThing *thing, bool pin) {
  if (!thing)
    return;
  std::lock_guard<std::mutex> lock(mutex);
  Find(thing).pinned = pin;
}

void Update(CWorld *wrld) {
  std::lock_guard<std::mutex> lock(mutex);
  if (!wrld || wrld->isLoadSave()) {
    Forget();
    return;
  }
  if (wrld->isLoadRegion()) {
    for (Mark &mark : marks)
      Take(mark);
    Forget();
    return;
  }
  if (marks.empty() || !CodeMatches())
    return;

  CMiniMap *miniMap = MiniMap();
  CGameScriptInterface *script = wrld->GetScriptInterface();
  if (!miniMap || !script)
    return;
  static CCharString *name = new CCharString((char *)graphicName);
  // cards are not drawn with the menu closed, they stay open all the same
  const bool menuShown = GetMenu().m_bIsActive;
  for (Mark &mark : marks) {
    CThing *thing = Target(mark);
    if (!thing) {
      mark.onMap = false;
      continue;
    }
    if (menuShown && mark.unseen < forgetAfter)
      ++mark.unseen;
    const bool wanted = mark.pinned || (SettingsMgr->bMarkSelected && mark.unseen < forgetAfter);
    if (!wanted) {
      Take(mark);
    } else if (!mark.onMap && GameFlow::WatchSaves(&BeforeSave) && !HasMarker(miniMap, thing)) {
      const int graphic = script->GetMiniMapGraphic(name);
      if (graphic > 0) {
        miniMap->AddMarker(thing, graphic);
        mark.onMap = true;
      }
    }
  }
}

} // namespace MapMarks
