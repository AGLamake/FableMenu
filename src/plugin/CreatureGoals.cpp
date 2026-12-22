/** Current action, goals and destination of a creature, with the lines drawn in the world. */
#include "CreatureGoals.h"
#include "GoalText.h"
#include "WorldPick.h"
#include "ui/Strings.h"
#include "../fable/Pointer.h"
#include "../fable/Thing.h"
#include "../fable/World.h"
#include "../fable/ThingComponents/CreatureModeManager.h"
#include "../gui/imgui/imgui.h"
#include "../gui/log.h"
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

namespace CreatureGoals {
namespace {

// the offsets in Fable.exe (the retail layouts of the classes differ in the creature itself)
constexpr int actionAt = 0x100, brainAt = 0x1A8;
constexpr int stateGroupAt = 0x38;
constexpr int navTargetAt = 0x1C, navFlagAt = 0x5A;
constexpr int navToPosAt = 0xB8;

constexpr size_t watchLimit = 16;
// how far from the creature a destination can be to be believed
constexpr float believeReach = 3000.0f;
constexpr DWORD readEvery = 250;
constexpr int pathSteps = 24;

struct Watched {
  // a weak pointer: reads back null once the creature is gone
  CIntelligentPointer *thing = nullptr;
  Goals goals;
  std::string logged;
  DWORD probed = 0;
};

std::vector<Watched> watched;
std::mutex mutex;

// the reads below take whatever the game holds; none of them may fall over
bool ReadBytes(const void *from, void *to, size_t size) {
  __try {
    memcpy(to, from, size);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool ReadPointer(const void *at, const void *&value) {
  uintptr_t word = 0;
  if (!ReadBytes(at, &word, sizeof(word)))
    return false;
  value = reinterpret_cast<const void *>(word);
  return value != nullptr;
}

// the name of the class of an object by way of its virtual table
bool ClassName(const void *object, char *out, size_t size) {
  __try {
    const char *const *table = *reinterpret_cast<const char *const *const *>(object);
    const char *locator = table[-1];
    const char *descriptor = *reinterpret_cast<const char *const *>(locator + 0xC);
    const char *name = descriptor + 8;
    if (strncmp(name, ".?A", 3) != 0)
      return false;
    strncpy_s(out, size, name + 4, _TRUNCATE);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

std::string ClassOf(const void *object) {
  char name[96] = {};
  return object && ClassName(object, name, sizeof(name)) ? name : std::string();
}

std::string CoreOf(const void *object) {
  const std::string name = ClassOf(object);
  return name.empty() ? name : GoalText::CoreName(name);
}

bool ReadPoint(const void *at, float *out) { return ReadBytes(at, out, 3 * sizeof(float)); }

bool Believed(const float *point, const float *from) {
  return !GoalText::IsNowhere(point) && GoalText::PlausiblePoint(point, from, believeReach);
}

// where the creature heads for: the point of the action that walks, else the
// target of its navigation
bool Destination(CThing *creature, const void *action, const std::string &actionClass, const float *from,
                 float *out) {
  if (action && actionClass.find("NavToPos") != std::string::npos &&
      ReadPoint(static_cast<const char *>(action) + navToPosAt, out) && Believed(out, from))
    return true;
  const char *nav = reinterpret_cast<const char *>(creature->GetTC(TCI_NAVIGATION));
  unsigned char got = 0;
  return nav && ReadBytes(nav + navFlagAt, &got, 1) && got == 1 && ReadPoint(nav + navTargetAt, out) &&
         Believed(out, from);
}

Goals Read(CThing *creature) {
  Goals goals;
  CVector *position = creature->GetPosition();
  if (!position)
    return goals;
  goals.position[0] = position->X;
  goals.position[1] = position->Y;
  goals.position[2] = position->Z;

  const char *base = reinterpret_cast<const char *>(creature);
  const void *action = nullptr;
  ReadPointer(base + actionAt, action);
  const std::string actionClass = ClassOf(action);
  goals.action = actionClass.empty() ? actionClass : GoalText::CoreName(actionClass);

  const void *brain = nullptr;
  if (ReadPointer(base + brainAt, brain) && ClassOf(brain).find("CAIBrain") == 0) {
    const void *group = nullptr;
    if (ReadPointer(static_cast<const char *>(brain) + stateGroupAt, group) &&
        ClassOf(group).find("CAIStateGroup") == 0)
      goals.activity = CoreOf(group);
  }

  if (creature->HasTC(TCI_ENTITY_MODE_MANAGER)) {
    auto *modes = static_cast<CTCCreatureModeManager *>(creature->GetTC(TCI_ENTITY_MODE_MANAGER));
    if (modes)
      goals.mode = CoreOf(modes->GetCurrentCreatureMode());
  }

  // the job of a villager sits somewhere around the brain
  for (int offset = 0x1A0; offset < 0x1D0 && goals.task.empty(); offset += 4) {
    const void *object = nullptr;
    if (ReadPointer(base + offset, object) && ClassOf(object).find("CVillageTask") == 0)
      goals.task = CoreOf(object);
  }

  goals.hasDestination = Destination(creature, action, actionClass, goals.position, goals.destination);
  if (goals.hasDestination)
    goals.distance = GoalText::Distance(goals.position, goals.destination);
  goals.valid = true;
  return goals;
}

CThing *Target(const Watched &entry) { return entry.thing ? **entry.thing : nullptr; }

// what lies where, to find the places in this Fable.exe
void Probe(CThing *creature) {
  const char *base = reinterpret_cast<const char *>(creature);
  const void *brain = nullptr;
  ReadPointer(base + brainAt, brain);
  std::string line = "brain " + ClassOf(brain) + ":";
  for (int offset = 0; brain && offset < 0xC0; offset += 4) {
    const void *object = nullptr;
    if (ReadPointer(static_cast<const char *>(brain) + offset, object) && !ClassOf(object).empty()) {
      char item[128];
      snprintf(item, sizeof(item), " +%X %s;", offset, ClassOf(object).c_str());
      line += item;
    }
  }
  LogDebug("Probe %s", line.c_str());
  // the state groups of the brain: a vector of (key, group) pairs somewhere before the active one
  for (int at = 0x28; brain && at <= 0x30; at += 4) {
    const char *first = nullptr, *last = nullptr;
    const void *a = nullptr, *z = nullptr;
    if (!ReadPointer(static_cast<const char *>(brain) + at, a) || !ReadPointer(static_cast<const char *>(brain) + at + 4, z))
      continue;
    first = static_cast<const char *>(a);
    last = static_cast<const char *>(z);
    if (last <= first || (last - first) % 8 != 0 || last - first > 0x400)
      continue;
    line = "groups at " + std::to_string(at) + ":";
    for (const char *item = first; item < last; item += 8) {
      unsigned key = 0;
      const void *group = nullptr;
      ReadBytes(item, &key, 4);
      ReadPointer(item + 4, group);
      unsigned char flags[4] = {};
      if (group)
        ReadBytes(static_cast<const char *>(group) + 0x10, flags, 4);
      char entry[160];
      snprintf(entry, sizeof(entry), " [%d %s %02X%02X%02X%02X]", (int)key, CoreOf(group).c_str(), flags[0], flags[1],
               flags[2], flags[3]);
      line += entry;
    }
    LogDebug("Probe %s", line.c_str());
    break;
  }
  line = "creature:";
  for (int offset = 0x140; offset < 0x240; offset += 4) {
    const void *object = nullptr;
    if (!ReadPointer(base + offset, object))
      continue;
    std::string name = ClassOf(object);
    if (name.empty()) {
      const void *inner = nullptr;
      if (ReadPointer(static_cast<const char *>(object) + 4, inner))
        name = ClassOf(inner);
      if (!name.empty())
        name = "->" + name;
    }
    if (!name.empty()) {
      char item[128];
      snprintf(item, sizeof(item), " +%X %s;", offset, name.c_str());
      line += item;
    }
  }
  LogDebug("Probe %s", line.c_str());
  const char *nav = reinterpret_cast<const char *>(creature->GetTC(TCI_NAVIGATION));
  CVector *where = creature->GetPosition();
  char here[64] = {};
  if (where)
    snprintf(here, sizeof(here), " at %.1f %.1f %.1f", where->X, where->Y, where->Z);
  // what the brain hands to the creature: anywhere in it can be the point to go to
  line = "output:";
  for (int offset = 0x44; brain && offset < 0x94; offset += 4) {
    unsigned word = 0;
    if (!ReadBytes(static_cast<const char *>(brain) + offset, &word, 4))
      break;
    float number;
    memcpy(&number, &word, 4);
    char item[48];
    snprintf(item, sizeof(item), " %02X:%08X(%.1f)", offset, word,
             std::isfinite(number) && std::fabs(number) < 1e6f ? number : 0.0f);
    line += item;
  }
  LogDebug("Probe %s%s", line.c_str(), here);
  line = "navigation " + ClassOf(nav) + here + ":";
  for (int offset = 0; nav && offset < 0x70; offset += 4) {
    unsigned word = 0;
    if (!ReadBytes(nav + offset, &word, 4))
      break;
    float number;
    memcpy(&number, &word, 4);
    char item[64];
    snprintf(item, sizeof(item), " %02X:%08X(%.1f)", offset, word, std::isfinite(number) && std::fabs(number) < 1e6f ? number : 0.0f);
    line += item;
  }
  LogDebug("Probe %s", line.c_str());
}

Watched *Find(CThing *thing) {
  for (Watched &entry : watched)
    if (Target(entry) == thing)
      return &entry;
  return nullptr;
}

std::string Describe(const Goals &goals) {
  char text[256];
  snprintf(text, sizeof(text), "activity %s, action %s, mode %s, task %s, destination %d (%.1f %.1f %.1f)",
           goals.activity.c_str(), goals.action.c_str(), goals.mode.c_str(), goals.task.c_str(),
           goals.hasDestination, goals.destination[0], goals.destination[1], goals.destination[2]);
  return text;
}

// a line over the world in pieces, so a part behind the camera is cut off and not the whole
void DrawPath(ImDrawList *draw, const WorldPick::Camera &camera, const ImVec2 &display, const float *from,
              const float *to, ImU32 colour) {
  bool previousShown = false;
  ImVec2 previous;
  for (int i = 0; i <= pathSteps; ++i) {
    const float t = (float)i / pathSteps;
    WorldPick::Point screen;
    if (!WorldPick::Project(camera, from[0] + (to[0] - from[0]) * t, from[1] + (to[1] - from[1]) * t,
                            from[2] + (to[2] - from[2]) * t, screen)) {
      previousShown = false;
      continue;
    }
    const WorldPick::Point p = WorldPick::ToDisplay(camera, screen, display.x, display.y);
    const ImVec2 now(p.x, p.y);
    if (previousShown)
      draw->AddLine(previous, now, colour, 2.5f);
    previous = now;
    previousShown = true;
  }
}

} // namespace

bool Watching(CThing *thing) {
  std::lock_guard<std::mutex> lock(mutex);
  return thing && Find(thing);
}

void Watch(CThing *thing, bool on) {
  if (!thing)
    return;
  std::lock_guard<std::mutex> lock(mutex);
  Watched *entry = Find(thing);
  if (!on) {
    if (entry) {
      entry->thing->Set(nullptr);
      entry->goals = Goals();
    }
    return;
  }
  if (entry)
    return;
  for (Watched &free : watched) {
    if (!Target(free)) {
      free.thing->Set(thing);
      free.goals = Goals();
      free.logged.clear();
      return;
    }
  }
  if (watched.size() >= watchLimit)
    return;
  Watched made;
  made.thing = new CIntelligentPointer(thing);
  watched.push_back(std::move(made));
}

Goals Latest(CThing *thing) {
  std::lock_guard<std::mutex> lock(mutex);
  const Watched *entry = thing ? Find(thing) : nullptr;
  return entry ? entry->goals : Goals();
}

std::string Title(const char *kind, const std::string &core) {
  if (core.empty())
    return core;
  const std::string &own = NewMenuText("NewMenu", std::string("goal_") + kind + "_" + core);
  return own.empty() ? GoalText::Words(core) : own;
}

void Update(CWorld *wrld) {
  static DWORD last = 0;
  const DWORD now = GetTickCount();
  if (!wrld || wrld->isLoadRegion() || wrld->isLoadSave() || now - last < readEvery)
    return;
  last = now;
  std::lock_guard<std::mutex> lock(mutex);
  for (Watched &entry : watched) {
    CThing *creature = Target(entry);
    if (!creature)
      continue;
    if (!creature->isThingAlive()) {
      entry.goals = Goals();
      continue;
    }
    entry.goals = Read(creature);
    if (now - entry.probed > 2000) {
      entry.probed = now;
      Probe(creature);
    }
    // what changes is written down, to check the reading against the game
    const std::string text = Describe(entry.goals);
    if (text != entry.logged) {
      entry.logged = text;
      LogDebug("Goals of %p: %s", (void *)creature, text.c_str());
    }
  }
}

void Draw() {
  std::lock_guard<std::mutex> lock(mutex);
  bool any = false;
  for (const Watched &entry : watched)
    any = any || entry.goals.valid;
  if (!any)
    return;
  WorldPick::Camera camera;
  if (!WorldPick::ReadCamera(camera))
    return;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImDrawList *draw = ImGui::GetBackgroundDrawList();
  const ImU32 line = IM_COL32(80, 220, 255, 230);
  for (const Watched &entry : watched) {
    const Goals &goals = entry.goals;
    if (!goals.valid)
      continue;
    // the label stands over the creature
    WorldPick::Point head;
    std::string label = Title("activity", goals.activity);
    const std::string action = Title("action", goals.action);
    if (!action.empty() && action != label)
      label += label.empty() ? action : " / " + action;
    if (!goals.hasDestination && label.empty())
      continue;
    if (WorldPick::Project(camera, goals.position[0], goals.position[1], goals.position[2] + 2.2f, head)) {
      const WorldPick::Point p = WorldPick::ToDisplay(camera, head, display.x, display.y);
      const ImVec2 size = ImGui::CalcTextSize(label.c_str());
      const ImVec2 at(p.x - size.x * 0.5f, p.y - size.y);
      draw->AddRectFilled(ImVec2(at.x - 4, at.y - 2), ImVec2(at.x + size.x + 4, at.y + size.y + 2),
                          IM_COL32(0, 0, 0, 150), 3.0f);
      draw->AddText(at, IM_COL32(255, 255, 255, 240), label.c_str());
    }
    if (!goals.hasDestination)
      continue;
    DrawPath(draw, camera, display, goals.position, goals.destination, line);
    WorldPick::Point end;
    if (WorldPick::Project(camera, goals.destination[0], goals.destination[1], goals.destination[2], end)) {
      const WorldPick::Point p = WorldPick::ToDisplay(camera, end, display.x, display.y);
      float radius = WorldPick::ScreenRadius(camera, goals.destination[0], goals.destination[1],
                                             goals.destination[2], 0.6f);
      radius = radius < 6.0f ? 6.0f : radius > 40.0f ? 40.0f : radius;
      draw->AddCircleFilled(ImVec2(p.x, p.y), radius * 0.35f, line);
      draw->AddCircle(ImVec2(p.x, p.y), radius, line, 24, 2.5f);
    }
  }
}

} // namespace CreatureGoals
