#include "HeroPreview.h"
#include "../fable/GameAccess.h"
#include "../fable/GameCamera.h"
#include <memory>
#include "BuildGhost.h"
#include "ThingTransform.h"
#include "menu/MenuCommon.h"

namespace HeroPreview {
namespace {

// in front of the hero
constexpr float distance = 2.5f;
// items in front of the camera: small ones can't be seen behind the hero
constexpr float itemDistance = 2.0f;
// it goes away when the menu stops asking for this long
constexpr DWORD keepMs = 500;

std::string wanted;
bool wantedCreature = false;
DWORD askedAt = 0;

std::unique_ptr<CIntelligentPointer> shown;
std::string shownName;

void Remove() {
  if (CThing *thing = shown ? **shown : nullptr)
    thing->Kill(false);
  shown.reset();
  shownName.clear();
}

bool Safe(const std::string &name, bool creature) {
  const auto entry = findValue(creature ? crt_dir : object_dir, name);
  return !isPairEmpty(entry) && entry.second.original == name && entry.second.crash != "1";
}

} // namespace

void Show(const std::string &name, bool creature) {
  wanted = name;
  wantedCreature = creature;
  askedAt = GetTickCount();
}

CThing *Thing() { return shown ? **shown : nullptr; }

void Update(CWorld *world, bool menuOpen) {
  if (!world) {
    shown.reset();
    shownName.clear();
    return;
  }
  CPlayer *player = Game::MainPlayer();
  CThing *hero = player ? player->GetCharacterThing() : nullptr;
  ThingTransform::State at;
  if (!menuOpen || !hero || world->isLoadRegion() || world->isLoadSave() || GetTickCount() - askedAt > keepMs ||
      !ThingTransform::Read(hero, at) || !Safe(wanted, wantedCreature)) {
    Remove();
    return;
  }

  CVector forward = at.orientation.Forward;
  const bool atCamera = !wantedCreature && TheCamera && TheCamera->forward.Magnitude() > 0;
  if (atCamera) {
    forward = TheCamera->forward;
    const float scale = itemDistance / forward.Magnitude();
    at.position = TheCamera->pos;
    at.position.X += forward.X * scale;
    at.position.Y += forward.Y * scale;
    at.position.Z += forward.Z * scale;
  }
  forward.Z = 0;
  const float length = forward.Magnitude2D();
  if (length <= 0)
    return;
  if (!atCamera) {
    at.position.X += forward.X / length * distance;
    at.position.Y += forward.Y / length * distance;
  }
  // facing the hero or the camera
  at.orientation.Forward = CVector(-forward.X / length, -forward.Y / length, 0);
  at.orientation.Up = CVector(0, 0, 1);

  if (shownName != wanted) {
    Remove();
    // remembered even on failure, so it is not tried every update
    shownName = wanted;
    if (CThing *thing = BuildGhost::Throwaway(wanted, wantedCreature, at.position))
      shown.reset(new CIntelligentPointer(thing));
    else
      LogWarning("No preview of %s", wanted.c_str());
  }
  CThing *thing = Thing();
  if (thing && thing->isThingAlive() && ThingTransform::CanWrite(thing))
    ThingTransform::Write(thing, at);
}

} // namespace HeroPreview
