#include "PickShape.h"
#include "VisibleShape.h"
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
constexpr unsigned int getEngine = 0x686A80;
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

// What CTCPhysicsBase::GetPhysicsMeshObject looks up before making the object:
// the number of the mesh and its entry of the bank. A thing without them makes
// the game fail inside, which can leave its memory broken
bool HasMesh(void *physics) {
  void **table = *static_cast<void ***>(physics);
  const unsigned short *info = static_cast<const unsigned short *>(
      reinterpret_cast<void *(__thiscall *)(void *)>(table[0x174 / 4])(physics));
  if (!info || !*info)
    return false;
  const unsigned char *engine =
      static_cast<const unsigned char *>(CallMethodAndReturn<void *, getEngine>(physics));
  if (!engine)
    return false;
  const unsigned char *bank = *reinterpret_cast<unsigned char *const *>(engine + 0x3C);
  if (!bank)
    return false;
  void *const *meshes = *reinterpret_cast<void *const *const *>(bank + 0x380);
  return meshes && meshes[*info];
}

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
    if (!physics || !HasMesh(physics))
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

Result Test(CThing *thing, int type, bool drawn, const float (&from)[3], const float (&to)[3], float (&point)[3],
            Way &way) {
  // creatures are moved by their bones, their triangles are not where they look
  if (drawn && type != 1) {
    way = Way::Drawn;
    const VisibleShape::Result seen = VisibleShape::Test(thing, from, to, point);
    if (seen != VisibleShape::Result::Unknown)
      return seen == VisibleShape::Result::Hit ? Result::Hit : Result::Miss;
  }
  way = Way::Game;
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
    if (result == failed) {
      LogWarning("Pick shape: the mesh test failed for thing kind %d, not tried again", def);
      broken.insert(def);
    }
    if (result != hit) {
      const int camera = CameraMesh(thing, from, to, point);
      if (camera == hit || result <= nothing)
        result = camera;
    }
  }
  return result == hit ? Result::Hit : result == miss ? Result::Miss : Result::Unknown;
}

} // namespace PickShape
