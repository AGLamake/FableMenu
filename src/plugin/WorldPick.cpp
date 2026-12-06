#include "WorldPick.h"
#include "../gui/log.h"
#include "../utils/MemoryMgr.h"
#include <cstring>

namespace WorldPick {
namespace {

// CEngine keeps its CEngineCamera here
constexpr uintptr_t engineCamera = 0x1436EA0;
constexpr size_t viewTransform = 0x80;
constexpr size_t halfWindowWidth = 0xB8;
constexpr size_t halfWindowHeight = 0xBC;
constexpr size_t windowCenterX = 0xC8;
constexpr size_t windowCenterY = 0xCC;

bool LayoutMatches() {
  static int state = 0;
  if (!state) {
    const bool ok =
        // CEngine::UpdateOffGameTickProcessInfo reads the camera pointer
        Memory::MemEquals(0xB23B58, {0x8b, 0x0d, 0xa0, 0x6e, 0x43, 0x01}) &&
        // the game's world to screen: view matrix, then window half size and center
        Memory::MemEquals(0xB24332, {0xd8, 0x89, 0x84, 0, 0, 0}) &&
        Memory::MemEquals(0xB243BA, {0xd8, 0x89, 0xb8, 0, 0, 0, 0xd8, 0xc9, 0xd8, 0x81, 0xc8, 0, 0, 0}) &&
        Memory::MemEquals(0xB243CC, {0xd8, 0x89, 0xbc, 0, 0, 0, 0xd8, 0x4c, 0x24, 0x04, 0xd8, 0xa9, 0xcc, 0, 0, 0});
    if (!ok)
      LogWarning("Object picking: camera code does not match this Fable.exe");
    state = ok ? 1 : -1;
  }
  return state > 0;
}

} // namespace

bool ReadCamera(Camera &camera) {
  if (!LayoutMatches())
    return false;
  const char *engine = *reinterpret_cast<char *const *>(engineCamera);
  if (!engine)
    return false;
  std::memcpy(camera.view, engine + viewTransform, sizeof(camera.view));
  camera.halfWidth = *reinterpret_cast<const float *>(engine + halfWindowWidth);
  camera.halfHeight = *reinterpret_cast<const float *>(engine + halfWindowHeight);
  camera.centerX = *reinterpret_cast<const float *>(engine + windowCenterX);
  camera.centerY = *reinterpret_cast<const float *>(engine + windowCenterY);
  return camera.halfWidth > 0 && camera.halfHeight > 0;
}

} // namespace WorldPick
