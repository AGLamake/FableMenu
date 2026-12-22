#include "PickProbe.h"
#include "WorldActions.h"
#include "../core.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <cmath>
#include <string>

namespace PickProbe {
namespace {

// CTCPhysicsBase::GetPhysicsMeshObject, returns the object by value
constexpr unsigned int getPhysicsMesh = 0x6B0850;
// CTCCameraCollision, the mesh the camera does not go through
constexpr unsigned int hasCameraMesh = 0x7E3010;
constexpr unsigned int getCameraMesh = 0x7E30A0;
// CPhysicsMeshObject
constexpr unsigned int meshIntersection = 0xA12450;
constexpr unsigned int meshDestroy = 0xA127D0;
// CTCHitLocations, the first one a line goes through
constexpr unsigned int hitLocationOnLine = 0x816AA0;

const ETCInterfaceType tcHitLocations = (ETCInterfaceType)0x7F;
const ETCInterfaceType tcCameraCollision = (ETCInterfaceType)0xF8;

bool CodeMatches() {
  static int state = 0;
  if (!state) {
    const bool ok = Memory::MemEquals(getPhysicsMesh, {0x51, 0x53, 0x56, 0x8B, 0xF1}) &&
                    Memory::MemEquals(hasCameraMesh, {0x8B, 0x41, 0x0C}) &&
                    Memory::MemEquals(getCameraMesh, {0x83, 0xEC, 0x44, 0x53}) &&
                    Memory::MemEquals(meshIntersection, {0x83, 0xEC, 0x4C, 0x53, 0x56}) &&
                    Memory::MemEquals(hitLocationOnLine, {0xE9});
    if (!ok)
      LogWarning("Pick probe: the code does not match this Fable.exe");
    state = ok ? 1 : -1;
  }
  return state > 0;
}

// bigger than CPhysicsMeshObject and CMeshIntersectionData
struct Buffer {
  unsigned int data[32];
};

struct Result {
  // -1 failed, 0 no mesh, 1 missed, 2 hit
  int state;
  float point[3];
};

// the mesh object was made in buffer; tests it and takes it down
Result TestMesh(Buffer &mesh, const float *from, const float *to) {
  Result result = {0, {}};
  // without a mesh the test would crash
  if (mesh.data[1]) {
    Buffer hit = {};
    const bool found = CallMethodAndReturn<bool, meshIntersection>((void *)&mesh, from, to, (void *)&hit);
    result.state = found ? 2 : 1;
    if (found)
      memcpy(result.point, hit.data, sizeof(result.point));
  }
  CallMethod<meshDestroy>((void *)&mesh);
  return result;
}

Result PhysicsMesh(CThing *thing, const float *from, const float *to) {
  __try {
    void *physics = thing->GetTC(TCI_PHYSICS);
    if (!physics)
      return {0, {}};
    Buffer mesh = {};
    CallMethod<getPhysicsMesh>(physics, (void *)&mesh);
    return TestMesh(mesh, from, to);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return {-1, {}};
  }
}

Result CameraMesh(CThing *thing, const float *from, const float *to) {
  __try {
    void *collision = thing->GetTC(tcCameraCollision);
    if (!collision || !CallMethodAndReturn<bool, hasCameraMesh>(collision))
      return {0, {}};
    Buffer mesh = {};
    CallMethod<getCameraMesh>(collision, (void *)&mesh);
    return TestMesh(mesh, from, to);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return {-1, {}};
  }
}

Result HitLocations(CThing *thing, const float *from, const float *to) {
  __try {
    void *locations = thing->GetTC(tcHitLocations);
    if (!locations)
      return {0, {}};
    float point[3] = {}, normal[3] = {};
    void *location = CallMethodAndReturn<void *, hitLocationOnLine>(locations, from, to, point, normal, 0.0f);
    Result result = {location ? 2 : 1, {}};
    if (location)
      memcpy(result.point, point, sizeof(point));
    return result;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return {-1, {}};
  }
}

std::string Text(const Result &result, const float *from) {
  if (result.state < 0)
    return "failed";
  if (result.state == 0)
    return "none";
  if (result.state == 1)
    return "miss";
  const float x = result.point[0] - from[0], y = result.point[1] - from[1], z = result.point[2] - from[2];
  char text[96];
  sprintf_s(text, "hit %.2f at %.1f %.1f %.1f", std::sqrt(x * x + y * y + z * z), result.point[0],
            result.point[1], result.point[2]);
  return text;
}

} // namespace

void Test(CThing *thing, int type, const char *name, const float (&from)[3], const float (&to)[3],
          float edge, float depth) {
  if (!CodeMatches())
    return;
  const float a[3] = {from[0], from[1], from[2]}, b[3] = {to[0], to[1], to[2]};
  const std::string title = name;
  WorldActions::QueueOnThing(thing, [type, title, a, b, edge, depth](CWorld *, CThing *thing) {
    const Result physics = PhysicsMesh(thing, a, b);
    const Result camera = CameraMesh(thing, a, b);
    const Result body = HitLocations(thing, a, b);
    LogInfo("Probe pick %p type %d %s: edge %.0f depth %.1f; mesh %s; camera %s; body %s", thing, type,
            title.c_str(), edge, depth, Text(physics, a).c_str(), Text(camera, a).c_str(),
            Text(body, a).c_str());
  });
}

} // namespace PickProbe
