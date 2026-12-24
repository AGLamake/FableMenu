/** Current action, goals and destination of a creature, with the lines drawn in the world. */
#include "CreatureGoals.h"
#include "Doings.h"
#include "GoalText.h"
#include "WorldPick.h"
#include "menu/MenuCommon.h"
#include "../fable/Pointer.h"
#include "../fable/Thing.h"
#include "../fable/World.h"
#include "../fable/ThingComponents/CreatureModeManager.h"
#include "../gui/imgui/imgui.h"
#include <windows.h>
#include "../gui/log.h"
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <vector>

namespace CreatureGoals {
namespace {

// the offsets in Fable.exe (the retail layouts of the classes differ in the creature itself)
constexpr int actionAt = 0x100, brainAt = 0x1A8;
constexpr int stateGroupAt = 0x38;
// the vector of (priority, group) pairs of the brain, and the flag of a group that says it may be chosen
constexpr int groupListAt = 0x28, groupEnabledAt = 0x12;
constexpr size_t groupLimit = 96;
// the flag a group is stopped by: the brain picks the next one
constexpr int groupTerminatedAt = 0x10;
// CAIBrain::InitStateGroups makes the groups of a definition and puts them into the brain by priority
constexpr uintptr_t initStateGroups = 0x88BF30;
// CBrainDef: the references, the vector of behaviours and the vector of those switched off
constexpr int defReferencesAt = 0x04, behavioursAt = 0x3C, brainDefSize = 0x80;
constexpr int navTargetAt = 0x1C;
// CThingAICreature::UpdateAI raises it when it gives the navigation a target
constexpr int navHeadingAt = 0x56;
// the kind of the navigator, what SetNavigatorToType looks for
constexpr int navigatorKindAt = 0x10;
// the navigator of the component and a node of the list of its waypoints
constexpr int navigatorAt = 0x0C, routeAt = 0x8C;
constexpr int routeLimit = 128;

constexpr size_t watchLimit = 16;
// how far from the creature a destination can be to be believed
constexpr float believeReach = 3000.0f;
// the time a step of the speed is measured over
constexpr DWORD speedSpan = 600;
constexpr DWORD readEvery = 250;
constexpr int pathSteps = 24;

struct Watched {
  // a weak pointer: reads back null once the creature is gone
  CIntelligentPointer *thing = nullptr;
  Goals goals;
  float lastPosition[3] = {};
  DWORD lastTick = 0;
  float speed = 0;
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

bool WriteByte(void *at, unsigned char value) {
  __try {
    *static_cast<unsigned char *>(at) = value;
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

// the groups of a brain as (priority, group), the highest priority first
std::vector<std::pair<int, const void *>> BrainGroups(const void *brain) {
  std::vector<std::pair<int, const void *>> groups;
  const void *first = nullptr, *last = nullptr;
  const char *list = static_cast<const char *>(brain) + groupListAt;
  if (!ReadPointer(list, first) || !ReadPointer(list + 4, last) || last <= first)
    return groups;
  const size_t bytes = static_cast<const char *>(last) - static_cast<const char *>(first);
  if (bytes % 8 != 0 || bytes > groupLimit * 8)
    return groups;
  for (const char *item = static_cast<const char *>(first); item < last; item += 8) {
    int key = 0;
    const void *group = nullptr;
    if (!ReadBytes(item, &key, 4) || !ReadPointer(item + 4, group) || ClassOf(group).find("CAIStateGroup") != 0)
      continue;
    groups.push_back({key, group});
  }
  return groups;
}

// CBrainBehaviour
struct Behaviour {
  int name;
  int priority;
  int scriptPriority;
};

// what a brain of the game says about one of its groups
bool FindBehaviour(const char *brain, const char *group, Behaviour &found) {
  const int index = DefIndex(brain);
  int def = 0;
  if (index > 0)
    CGameDefinitionManager::GetDefinitionManager()->GetOpinionPersonalitDef(index, &def);
  if (!def)
    return false;
  // the reference taken for us, the manager keeps its own
  --*reinterpret_cast<int *>(def + defReferencesAt);
  const Behaviour *const *list = reinterpret_cast<const Behaviour *const *>(def + behavioursAt);
  for (const Behaviour *item = list[0]; item && item < list[1]; ++item) {
    CCharString name;
    CDefString::GetString(&name, item->name);
    const char *text = name.GetStringData();
    if (text && !strcmp(text, group)) {
      found = *item;
      return true;
    }
  }
  return false;
}

// the group gets into the brain after everything that can fail
bool InitGroups(const void *brain, void *def) {
  __try {
    CallMethod<initStateGroups, const void *, void *>(brain, def);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool ReadPoint(const void *at, float *out) { return ReadBytes(at, out, 3 * sizeof(float)); }

bool Believed(const float *point, const float *from) {
  return !GoalText::IsNowhere(point) && GoalText::PlausiblePoint(point, from, believeReach);
}

// where the creature heads for: the target of its navigation, which the game
// leaves in place after the arrival
bool Destination(CThing *creature, const float *from, float *out) {
  const char *nav = reinterpret_cast<const char *>(creature->GetTC(TCI_NAVIGATION));
  return nav && ReadPoint(nav + navTargetAt, out) && Believed(out, from);
}

bool Heading(CThing *creature) {
  const char *nav = reinterpret_cast<const char *>(creature->GetTC(TCI_NAVIGATION));
  unsigned char heading = 0;
  return nav && ReadBytes(nav + navHeadingAt, &heading, 1) && heading == 1;
}

// for the detailed log: which navigator takes the creature where
void LogNavigation(CThing *creature, const Goals &goals, float speed) {
  const char *nav = reinterpret_cast<const char *>(creature->GetTC(TCI_NAVIGATION));
  const void *navigator = nullptr;
  unsigned char kind = 0;
  if (nav && ReadPointer(nav + navigatorAt, navigator))
    ReadBytes(static_cast<const char *>(navigator) + navigatorKindAt, &kind, 1);
  LogDebug("Goals of %p: navigator %s %d, heading %d, speed %.2f, distance %.1f, path %d, points %d", (void *)creature,
           nav ? ClassOf(navigator).c_str() : "none", kind, Heading(creature), speed, goals.distance,
           goals.hasDestination, (int)goals.way.size());
}

// the waypoints of the route the navigator walks by, round its list
std::vector<GoalText::Spot> RouteRing(CThing *creature) {
  std::vector<GoalText::Spot> ring;
  const char *nav = reinterpret_cast<const char *>(creature->GetTC(TCI_NAVIGATION));
  const void *navigator = nullptr, *start = nullptr;
  if (!nav || !ReadPointer(nav + navigatorAt, navigator) || ClassOf(navigator).find("CNavigatorAStar") != 0 ||
      !ReadPointer(static_cast<const char *>(navigator) + routeAt, start))
    return ring;
  const void *node = start;
  for (int i = 0; i < routeLimit; ++i) {
    GoalText::Spot spot;
    const void *next = nullptr;
    if (!ReadBytes(static_cast<const char *>(node) + 8, &spot, sizeof(spot)) || !ReadPointer(node, next))
      break;
    ring.push_back(spot);
    if (next == start)
      return ring;
    node = next;
  }
  ring.clear();
  return ring;
}

Goals Read(CThing *creature, float speed) {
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
    for (const auto &entry : BrainGroups(brain)) {
      unsigned char enabled = 1;
      ReadBytes(static_cast<const char *>(entry.second) + groupEnabledAt, &enabled, 1);
      Group made;
      made.key = entry.first;
      made.core = CoreOf(entry.second);
      made.enabled = enabled != 0;
      made.active = entry.second == group;
      goals.groups.push_back(made);
    }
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

  const bool heading = Heading(creature);
  goals.moving = GoalText::IsWalking(speed, heading);
  if (Destination(creature, goals.position, goals.destination)) {
    goals.distance = GoalText::Distance(goals.position, goals.destination);
    goals.hasDestination = goals.moving && GoalText::IsAhead(goals.distance, heading);
    if (goals.hasDestination)
      goals.way = GoalText::WayAhead(RouteRing(creature), {goals.position[0], goals.position[1]},
                                     {goals.destination[0], goals.destination[1]});
  }
  goals.valid = true;
  return goals;
}

CThing *Target(const Watched &entry) { return entry.thing ? **entry.thing : nullptr; }

Watched *Find(CThing *thing) {
  for (Watched &entry : watched)
    if (Target(entry) == thing)
      return &entry;
  return nullptr;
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
      entry->lastTick = 0;
      entry->speed = 0;
    }
    return;
  }
  if (entry)
    return;
  for (Watched &free : watched) {
    if (!Target(free)) {
      free.thing->Set(thing);
      free.goals = Goals();
      free.lastTick = 0;
      free.speed = 0;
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

void SetGroupEnabled(CThing *creature, int key, const std::string &core, bool enabled) {
  const void *brain = nullptr;
  if (!creature || !ReadPointer(reinterpret_cast<const char *>(creature) + brainAt, brain) ||
      ClassOf(brain).find("CAIBrain") != 0)
    return;
  const void *active = nullptr;
  ReadPointer(static_cast<const char *>(brain) + stateGroupAt, active);
  for (const auto &entry : BrainGroups(brain)) {
    if (entry.first != key || CoreOf(entry.second) != core)
      continue;
    char *group = const_cast<char *>(static_cast<const char *>(entry.second));
    WriteByte(group + groupEnabledAt, enabled ? 1 : 0);
    // a running group goes on until it ends, so it is told to
    if (!enabled && entry.second == active)
      WriteByte(group + groupTerminatedAt, 1);
    LogDebug("Doing %d of %p %s, was running %d", key, (void *)creature, enabled ? "on" : "off", entry.second == active);
  }
}

void ShowGroupEnabled(CThing *creature, int key, const std::string &core, bool enabled) {
  std::lock_guard<std::mutex> lock(mutex);
  if (Watched *entry = Find(creature))
    for (Group &group : entry->goals.groups)
      if (group.key == key && group.core == core)
        group.enabled = enabled;
}

bool CanTakeUp(CThing *creature, const std::string &core) {
  const Doings::Doing *doing = Doings::Find(core);
  if (!creature || !doing)
    return false;
  const ECreatureType type = creature->GetCreatureType();
  return Doings::Fits(*doing, type != NOT_HUMAN, type == HUMAN_CHILD,
                      [creature](ETCInterfaceType need) { return creature->HasTC(need); });
}

bool AddGroup(CThing *creature, const std::string &core) {
  const void *brain = nullptr;
  if (!creature || !creature->isThingAlive() ||
      !ReadPointer(reinterpret_cast<const char *>(creature) + brainAt, brain) ||
      ClassOf(brain).find("CAIBrain") != 0 || !CanTakeUp(creature, core))
    return false;
  const auto before = BrainGroups(brain);
  for (const auto &entry : before)
    if (CoreOf(entry.second) == core)
      return false;
  if (before.size() >= groupLimit)
    return false;
  if (!Memory::MemEquals(initStateGroups, {0x83, 0xec, 0x18, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x24})) {
    LogWarning("A doing can't be added: the game code is different");
    return false;
  }
  const Doings::Doing *doing = Doings::Find(core);
  Behaviour behaviour;
  if (!FindBehaviour(doing->brain, doing->group, behaviour)) {
    LogWarning("%s has no doing %s", doing->brain, doing->group);
    return false;
  }

  // a definition with this doing alone; the game drops one reference and must not free it
  int def[brainDefSize / sizeof(int)] = {};
  def[defReferencesAt / sizeof(int)] = 2;
  def[behavioursAt / sizeof(int)] = reinterpret_cast<int>(&behaviour);
  def[behavioursAt / sizeof(int) + 1] = reinterpret_cast<int>(&behaviour + 1);
  const bool made = InitGroups(brain, def) && BrainGroups(brain).size() == before.size() + 1;
  if (made)
    LogInfo("Doing %s given to %p with priority %d", core.c_str(), (void *)creature, behaviour.priority);
  else
    LogWarning("Doing %s was not given to %p", core.c_str(), (void *)creature);
  return made;
}

std::string Title(Kind kind, const std::string &core) {
  if (core.empty())
    return core;
  // the lists go by id, so their names are looked up through a table of its own
  static const std::map<std::string, Translation> *lists[] = {&goal_activities_dir, &goal_actions_dir,
                                                               &goal_modes_dir};
  static std::map<std::string, std::string> titles[3];
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    generation = dictionaryGeneration;
    for (int i = 0; i < 3; ++i) {
      titles[i].clear();
      for (const auto &entry : *lists[i])
        titles[i][entry.second.original] = entry.second.translate;
    }
  }
  const auto &names = titles[static_cast<int>(kind)];
  const auto it = names.find(core);
  // a name of the class that is not listed still reads as words
  return it != names.end() && it->second != core ? it->second : GoalText::Words(core);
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
    CVector *position = creature->GetPosition();
    if (position) {
      const float here[3] = {position->X, position->Y, position->Z};
      if (!entry.lastTick) {
        memcpy(entry.lastPosition, here, sizeof(here));
        entry.lastTick = now;
      } else if (now - entry.lastTick >= speedSpan) {
        entry.speed = GoalText::Distance(here, entry.lastPosition) * 1000.0f / (now - entry.lastTick);
        memcpy(entry.lastPosition, here, sizeof(here));
        entry.lastTick = now;
      }
    }
    const bool known = entry.goals.valid, moved = entry.goals.moving, shown = entry.goals.hasDestination;
    entry.goals = Read(creature, entry.speed);
    if (!known || entry.goals.moving != moved || entry.goals.hasDestination != shown)
      LogNavigation(creature, entry.goals, entry.speed);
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
    std::string label = Title(Kind::Activity, goals.activity);
    const std::string action = Title(Kind::Action, goals.action);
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
    if (goals.way.size() < 2) {
      DrawPath(draw, camera, display, goals.position, goals.destination, line);
    } else {
      // the waypoints are flat, the height goes from the creature to the goal along the way
      float length = 0;
      for (size_t i = 1; i < goals.way.size(); ++i)
        length += GoalText::SpotDistance(goals.way[i - 1], goals.way[i]);
      float walked = 0;
      float from[3] = {goals.position[0], goals.position[1], goals.position[2]};
      for (size_t i = 1; i < goals.way.size(); ++i) {
        walked += GoalText::SpotDistance(goals.way[i - 1], goals.way[i]);
        const float t = length > 0 ? walked / length : 1;
        const float to[3] = {goals.way[i].x, goals.way[i].y,
                             goals.position[2] + (goals.destination[2] - goals.position[2]) * t};
        DrawPath(draw, camera, display, from, to, line);
        memcpy(from, to, sizeof(to));
      }
    }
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
