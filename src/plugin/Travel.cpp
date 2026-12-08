#include "Travel.h"

#include "GameFlow.h"
#include "ThingTransform.h"
#include "menu/MenuCommon.h"
#include "../gui/log.h"
#include <atomic>

namespace Travel {
namespace {

// level markers like MARKER_BASIC are destroyed right after spawning
constexpr const char *markerObject = "OBJECT_MARKER";
constexpr const char *markerGraphic = "HUD_ORB_RED_SMALL";

std::atomic<int> pending{0};
std::atomic<int> openedTeleporters{-1};
std::atomic<int> totalTeleporters{0};
std::atomic<int> followers{-1};
std::atomic<bool> hasPreviousRecall{false};
std::atomic<bool> hasMarker{false};
std::atomic<bool> markerFailed{false};

CVector previousRecall;
float previousRecallAngle = 0.0f;

// game weak pointer: reads back null once the thing is gone
CIntelligentPointer *marker = nullptr;
// set while the marker is out of the world for a save
bool restoreMarker = false;
CVector restorePos;

CThing *Hero() {
  CPlayerManager *players = CMainGameComponent::Get()->GetPlayerManager();
  CPlayer *plr = players ? players->GetMainPlayer() : nullptr;
  return plr ? plr->GetCharacterThing() : nullptr;
}

CThing *MarkerThing() { return marker ? **marker : nullptr; }

// same filter the game's thing search uses: live, active and in a map
bool IsSearchable(const CThing *thing) {
  const unsigned char flags = reinterpret_cast<const unsigned char *>(thing)[0x91];
  return (flags & 4) && (flags & 8) && !(flags & 1) && !(flags & 0x20);
}

void OpenTeleporters(CWorld *wrld) {
  CThingSearchTools *search = wrld->GetThingSearchTools();
  auto *list = search ? reinterpret_cast<FableList *>(search->PeekClassList()) : nullptr;
  if (!list || !list->head)
    return;

  int opened = 0, total = 0;
  FableList::Node *head = list->head;
  FableList::Node *node = head->next;
  for (int count = 0; node && node != head && count < 100000; ++count, node = node->next) {
    CThing *thing = node->value;
    if (!thing || !IsSearchable(thing) || !thing->HasTC(TCI_TELEPORTER))
      continue;
    auto *teleporter = reinterpret_cast<CTCTeleporter *>(thing->GetTC(TCI_TELEPORTER));
    if (!teleporter)
      continue;
    ++total;
    if (!teleporter->m_bActive) {
      teleporter->SetAsActive(true);
      ++opened;
    }
  }
  totalTeleporters.store(total);
  openedTeleporters.store(opened);
  LogInfo("Teleporters: %d opened, %d total", opened, total);
}

// the game moves only followers it finds a free spot for, the rest are put
// right on the hero
void GatherFollowers(CGameScriptInterface *script, CThing *hero) {
  script->TeleportAllFollowersToHeroPosition();

  int total = 0, moved = 0;
  if (hero->HasTC(TCI_FOLLOWED)) {
    auto *followed = reinterpret_cast<CTCFollowed *>(hero->GetTC(TCI_FOLLOWED));
    for (CThing *follower : followed->GetFollowers()) {
      ++total;
      ThingTransform::State state;
      if (!ThingTransform::Read(follower, state))
        continue;
      const CVector *to = hero->GetPosition();
      const float x = state.position.X - to->X, y = state.position.Y - to->Y;
      if (x * x + y * y <= 4.0f)
        continue;
      state.position = *to;
      if (ThingTransform::Write(follower, state))
        ++moved;
    }
  }
  followers.store(total);
  LogInfo("Followers: %d, %d of them put on the hero", total, moved);
}

void RemoveMarker() {
  if (CThing *thing = MarkerThing()) {
    CHUD *hud = GetHud();
    if (hud && hud->GetMiniMap())
      hud->GetMiniMap()->RemoveMarker(thing);
    thing->Kill(false);
  }
  if (marker)
    marker->Set(nullptr);
}

// The marker is a real object: keep it out of saves and put it back on the
// next world update
void BeforeSave() {
  if (CThing *thing = MarkerThing()) {
    restorePos = *thing->GetPosition();
    restoreMarker = true;
    RemoveMarker();
  }
}

bool PlaceMarker(CGameScriptInterface *script, const CVector &where) {
  RemoveMarker();
  if (!GameFlow::WatchSaves(&BeforeSave)) {
    LogWarning("Map marker needs the save hook");
    return false;
  }

  CHUD *hud = GetHud();
  CMiniMap *miniMap = hud ? hud->GetMiniMap() : nullptr;
  CCharString graphicName((char *)markerGraphic);
  const int graphic = script->GetMiniMapGraphic(&graphicName);
  const int id = CThing::GetThingID((char *)markerObject);
  if (!miniMap || graphic <= 0 || id <= 0) {
    LogWarning("Map marker unavailable (graphic %d, object %d)", graphic, id);
    return false;
  }

  CVector pos = where;
  CThing *thing = CreateThing(id, &pos, 0, 0, 0, (char *)"obj");
  if (!thing)
    return false;
  miniMap->AddMarker(thing, graphic);
  if (!marker)
    marker = new CIntelligentPointer(thing);
  else
    marker->Set(thing);
  return true;
}

void Run(Action action, CWorld *wrld) {
  CGameScriptInterface *script = wrld->GetScriptInterface();
  CThing *hero = Hero();
  if (!script || !hero)
    return;

  switch (action) {
  case Action::OpenTeleporters:
    OpenTeleporters(wrld);
    break;
  case Action::SetRecallHere:
    if (!hasPreviousRecall.load()) {
      script->GetGuildSealRecallPos(&previousRecall);
      previousRecallAngle = script->GetGuildSealRecallAngleXY();
      hasPreviousRecall.store(true);
    }
    script->SetGuildSealRecallLocation(hero->GetPosition(),
                                       script->GetGuildSealRecallAngleXY());
    break;
  case Action::RestoreRecall:
    if (hasPreviousRecall.load()) {
      script->SetGuildSealRecallLocation(&previousRecall, previousRecallAngle);
      hasPreviousRecall.store(false);
    }
    break;
  case Action::GatherFollowers:
    GatherFollowers(script, hero);
    break;
  case Action::PlaceMarker:
    markerFailed.store(!PlaceMarker(script, *hero->GetPosition()));
    break;
  case Action::RemoveMarker:
    RemoveMarker();
    break;
  case Action::GoToMarker:
    if (CThing *thing = MarkerThing())
      *hero->GetPosition() = *thing->GetPosition();
    break;
  default:
    break;
  }
}

} // namespace

bool Request(Action action) {
  int expected = 0;
  return pending.compare_exchange_strong(expected, static_cast<int>(action));
}

bool Busy() { return pending.load() != 0; }
int OpenedTeleporters() { return openedTeleporters.load(); }
int TotalTeleporters() { return totalTeleporters.load(); }
int Followers() { return followers.load(); }
bool HasPreviousRecall() { return hasPreviousRecall.load(); }
bool HasMarker() { return hasMarker.load(); }
bool MarkerFailed() { return markerFailed.load(); }

void Update(CWorld *wrld) {
  if (!wrld || wrld->isLoadSave()) {
    // the old world goes away, nothing of it is ours to restore
    if (marker)
      marker->Set(nullptr);
    restoreMarker = false;
    hasMarker.store(false);
    hasPreviousRecall.store(false);
    openedTeleporters.store(-1);
    followers.store(-1);
    pending.store(0);
    return;
  }
  if (wrld->isLoadRegion()) {
    // the marker belongs to the region being left, don't let it into the save
    RemoveMarker();
    restoreMarker = false;
    hasMarker.store(false);
    pending.store(0);
    return;
  }

  if (restoreMarker) {
    restoreMarker = false;
    CGameScriptInterface *script = wrld->GetScriptInterface();
    if (script && !PlaceMarker(script, restorePos))
      markerFailed.store(true);
  }

  const Action action = static_cast<Action>(pending.load());
  if (action != Action::None) {
    Run(action, wrld);
    pending.store(0);
  }
  hasMarker.store(MarkerThing() != nullptr);
}

} // namespace Travel
