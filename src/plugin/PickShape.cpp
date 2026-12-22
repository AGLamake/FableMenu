#include "PickShape.h"
#include "../core.h"
#include "../fable/Thing.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <cstring>
#include <set>

namespace PickShape {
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
      LogWarning("Pick shape: the code does not match this Fable.exe");
    state = ok ? 1 : -1;
  }
  return state > 0;
}

// bigger than CPhysicsMeshObject and CMeshIntersectionData
struct Buffer {
  unsigned int data[32];
};

// -1 the call failed, 0 nothing to test, else Miss or Hit
constexpr int failed = -1;
constexpr int nothing = 0;
constexpr int miss = 1;
constexpr int hit = 2;

// the mesh object was made in buffer; tests it and takes it down
int TestMesh(Buffer &mesh, const float *from, const float *to, float *point) {
  int result = nothing;
  // without a mesh the test would crash
  if (mesh.data[1]) {
    Buffer found = {};
    result = miss;
    if (CallMethodAndReturn<bool, meshIntersection>((void *)&mesh, from, to, (void *)&found)) {
      memcpy(point, found.data, 3 * sizeof(float));
      result = hit;
    }
  }
  CallMethod<meshDestroy>((void *)&mesh);
  return result;
}

int PhysicsMesh(CThing *thing, const float *from, const float *to, float *point) {
  __try {
    void *physics = thing->GetTC(TCI_PHYSICS);
    if (!physics)
      return nothing;
    Buffer mesh = {};
    CallMethod<getPhysicsMesh>(physics, (void *)&mesh);
    return TestMesh(mesh, from, to, point);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return failed;
  }
}

int CameraMesh(CThing *thing, const float *from, const float *to, float *point) {
  __try {
    void *collision = thing->GetTC(tcCameraCollision);
    if (!collision || !CallMethodAndReturn<bool, hasCameraMesh>(collision))
      return nothing;
    Buffer mesh = {};
    CallMethod<getCameraMesh>(collision, (void *)&mesh);
    return TestMesh(mesh, from, to, point);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return failed;
  }
}

int HitLocations(CThing *thing, const float *from, const float *to, float *point) {
  __try {
    void *locations = thing->GetTC(tcHitLocations);
    if (!locations)
      return nothing;
    float normal[3] = {};
    return CallMethodAndReturn<void *, hitLocationOnLine>(locations, from, to, point, normal, 0.0f) ? hit : miss;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return failed;
  }
}

} // namespace

Result Test(CThing *thing, int type, const float (&from)[3], const float (&to)[3], float (&point)[3]) {
  if (!CodeMatches())
    return Result::Unknown;
  // some small things make the game fail on their mesh, asked only once
  static std::set<int> broken;
  const int def = thing->GetDefName().tablePos;
  int result = nothing;
  if (type == 1) {
    // creatures have no mesh of their own, their body is made of hit locations
    result = HitLocations(thing, from, to, point);
  } else if (!broken.count(def)) {
    result = PhysicsMesh(thing, from, to, point);
    if (result == failed)
      broken.insert(def);
    if (result != hit) {
      const int camera = CameraMesh(thing, from, to, point);
      if (camera == hit || result <= nothing)
        result = camera;
    }
  }
  return result == hit ? Result::Hit : result == miss ? Result::Miss : Result::Unknown;
}

} // namespace PickShape
