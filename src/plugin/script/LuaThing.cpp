#include "LuaThing.h"
#include "api/ApiObjects.h"
#include "../menu/MenuCommon.h"
#include "../../core.h"
#include "../../fable/GameAccess.h"
#include "../../fable/Pointer.h"
#include <cstring>

namespace LuaThing {

namespace {

struct Handle {
  CIntelligentPointer *thing;
  unsigned generation;
  bool killable;
};

unsigned generation = 1;

void Release(void *data) {
  Handle *handle = static_cast<Handle *>(data);
  delete handle->thing;
  delete handle;
}

// a thing or a part of it, such as the attitude of a creature
bool OfThing(const Api::Object &object) {
  if (Api::Description().Is(*object.cls, "Thing"))
    return true;
  // parts of a thing that stand for it
  static const char *const parts[] = {"Attitude", "Effect", "Container", "Look",
                                      "ThingLight", "Hands", "Marriage", "CreatureModes"};
  for (const char *part : parts) {
    if (object.cls->name == part)
      return true;
  }
  return false;
}

Api::Object *Holder(lua_State *L, int idx) {
  Api::Object *object = Api::Test(L, idx);
  return object && OfThing(*object) ? object : nullptr;
}

// what the object stands for, null if it is gone; no handle is the hero, who is
// looked up every time
CThing *Resolve(const Api::Object &object) {
  const Handle *handle = static_cast<const Handle *>(object.data);
  if (!handle)
    return Game::Hero();
  return handle->generation == generation ? **handle->thing : nullptr;
}

// the definitions the menu itself can make
bool IsCreature(const std::string &name) {
  for (const auto &entry : crt_dir) {
    if (entry.second.original == name)
      return true;
  }
  return false;
}

bool IsBuilding(const std::string &name) {
  for (const auto &entry : building_dir) {
    if (entry.second.original == name)
      return true;
  }
  return false;
}

// CGameScriptInterface::GetRegionName in the Steam Fable.exe
bool RegionNameMatches() {
  static const unsigned char code[] = {0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0x8b, 0x01, 0xff, 0x50, 0x34};
  return memcmp(reinterpret_cast<const void *>(0x88E340), code, sizeof(code)) == 0;
}

} // namespace

std::string DefName(CThing *thing) {
  if (!thing->HasDefinition())
    return "";
  const CDefString def = thing->GetDefName();
  CCharString buffer;
  CDefString::GetString(&buffer, def.tablePos);
  const char *name = buffer.GetStringData();
  return name ? name : "";
}

std::string RegionName() {
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  if (!script || !RegionNameMatches())
    return "";
  CCharString *region = CallMethodAndReturn<CCharString *, 0x88E340, CGameScriptInterface *>(script);
  const char *name = region ? region->GetStringData() : nullptr;
  return name ? name : "";
}

int Hour() {
  CWorld *world = Game::World();
  const float *time = world ? world->GetDayTime() : nullptr;
  return time && *time >= 0.0f && *time <= 1.0f ? static_cast<int>(*time * 24.0f) % 24 : -1;
}

void NewWorld() { generation++; }

LuaTasks::Use Describe(CThing *thing) {
  LuaTasks::Use use;
  use.def = DefName(thing);
  if (const CVector *position = thing->GetPosition()) {
    use.x = position->X;
    use.y = position->Y;
    use.z = position->Z;
  }
  use.region = RegionName();
  return use;
}

void Push(lua_State *L, CThing *thing, const char *cls) {
  if (!thing) {
    lua_pushnil(L);
    return;
  }
  Handle *handle = new Handle{new CIntelligentPointer(thing), generation, true};
  if (!cls) {
    const std::string name = DefName(thing);
    cls = IsCreature(name) ? "Creature" : thing->HasTC(TCI_BUYABLE_HOUSE) || IsBuilding(name) ? "Building" : "Thing";
  }
  Api::Push(L, cls, handle, Release);
}

bool Same(const Api::Object &first, const Api::Object &second) {
  // other objects keep data of their own
  if (!OfThing(first))
    return false;
  CThing *thing = Resolve(first);
  return thing && thing == Resolve(second);
}

// empty for what is not a thing of the world, the class is said then
std::string Text(const Api::Object &object) {
  if (!Api::Description().Is(*object.cls, "Thing"))
    return "";
  if (!object.data)
    return "hero";
  CThing *thing = Resolve(object);
  return "thing " + (thing ? DefName(thing) : std::string("(gone)"));
}

CThing *Find(lua_State *L, int idx) {
  const Api::Object *object = Holder(L, idx);
  return object ? Resolve(*object) : nullptr;
}

CThing *Check(lua_State *L, int idx) {
  const Api::Object *object = Holder(L, idx);
  if (!object)
    Api::Fail(L, "bad_value", "api_need_thing", "an object of the world is needed");
  CThing *thing = Resolve(*object);
  if (!thing) {
    if (object->data)
      Api::Fail(L, "gone", "api_gone", "this object is gone");
    Api::Fail(L, "no_hero", "api_no_hero", "there is no hero now");
  }
  return thing;
}

bool Killable(lua_State *L, int idx) {
  const Api::Object *object = Holder(L, idx);
  const Handle *handle = object ? static_cast<const Handle *>(object->data) : nullptr;
  return !handle || handle->killable;
}

void SetKillable(lua_State *L, int idx, bool killable) {
  const Api::Object *object = Holder(L, idx);
  if (Handle *handle = object ? static_cast<Handle *>(object->data) : nullptr)
    handle->killable = killable;
}

} // namespace LuaThing
