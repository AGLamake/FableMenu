#include "FollowCamera.h"

#include "EditorCamera.h"
#include "InputLimits.h"
#include "Menu.h"
#include "../core.h"
#include "../fable/GameCamera.h"
#include "../gui/log.h"
#include "../utils/IniReader.h"
#include "../utils/MemoryMgr.h"
#include "../utils/ModPaths.h"

namespace FollowCamera {
namespace {

// the update of NCameraModes::CPCMouseLook, ebp is the mode and eax its CCameraModeDef
constexpr uintptr_t focalCall = 0x873E60;
constexpr uintptr_t focalPos = 0x4C10E0;
constexpr uintptr_t readDolly = 0x873E68;     // mov edx, [eax + DollyLength]
constexpr uintptr_t readTiltUp = 0x8740FE;    // fld [eax + ThetaAngleLimitUp]
constexpr uintptr_t readTiltDown = 0x874128;  // fld [eax + ThetaAngleLimitDown]

float distance = 1.0f;
float height = 0.0f;
float side = 0.0f;
bool freeTilt = false;
// degrees left to the vertical
float tiltLimit = 2.0f;

void __fastcall Focal(void *appearance, void *, CVector *at) {
  CallMethod<focalPos, void *, CVector *>(appearance, at);
  at->Z += height;
  if (side != 0.0f && TheCamera) {
    float right[3];
    EditorCamera::Right(TheCamera->forward.X, TheCamera->forward.Y, right);
    at->X += right[0] * side;
    at->Y += right[1] * side;
  }
}

__declspec(naked) void DollyStub() {
  __asm {
    fld dword ptr [eax + 0xB0]
    fmul dword ptr [distance]
    push edx
    fstp dword ptr [esp]
    pop edx
    ret
  }
}

__declspec(naked) void TiltUpStub() {
  __asm {
    cmp byte ptr [freeTilt], 0
    jne own
    fld dword ptr [eax + 0xBC]
    ret
  own:
    fld dword ptr [tiltLimit]
    ret
  }
}

__declspec(naked) void TiltDownStub() {
  __asm {
    cmp byte ptr [freeTilt], 0
    jne own
    fld dword ptr [eax + 0xC0]
    ret
  own:
    fld dword ptr [tiltLimit]
    ret
  }
}

float Read(CIniReader &user, const char *key, float usual, float from, float to) {
  const float stored = user.ReadFloat("FollowCamera", key, usual);
  float value = usual;
  // text that is not a number reads as zero
  if (stored != 0.0f)
    InputLimits::Accept(stored, from, to, value);
  return value;
}

void Load() {
  static const bool loaded = [] {
    CIniReader user((char *)MOD_USER_INI);
    distance = Read(user, "Distance", 1.0f, minDistance, maxDistance);
    height = Read(user, "Height", 0.0f, -maxHeight, maxHeight);
    side = Read(user, "Side", 0.0f, -maxSide, maxSide);
    freeTilt = Read(user, "FreeTilt", 0.0f, 0.0f, 1.0f) != 0.0f;
    return true;
  }();
  (void)loaded;
}

void Save() {
  CIniReader user((char *)MOD_USER_INI);
  user.WriteFloat("FollowCamera", "Distance", distance);
  user.WriteFloat("FollowCamera", "Height", height);
  user.WriteFloat("FollowCamera", "Side", side);
  user.WriteFloat("FollowCamera", "FreeTilt", freeTilt ? 1.0f : 0.0f);
}

void Set(float &target, float value, float from, float to) {
  Load();
  if (InputLimits::Accept(value, from, to, value)) {
    target = value;
    Save();
  }
}

} // namespace

bool Available() {
  static const bool matches =
      Memory::MemEquals(0x873E58, {0x8d, 0x4c, 0x24, 0x4c, 0x51, 0x8b, 0x48, 0x64, 0xe8, 0x7b, 0xd2, 0xc4,
                                   0xff, 0x8b, 0x45, 0x44, 0x8b, 0x90, 0xb0, 0x00, 0x00, 0x00}) &&
      Memory::MemEquals(readTiltUp, {0xd9, 0x80, 0xbc, 0x00, 0x00, 0x00}) &&
      Memory::MemEquals(readTiltDown, {0xd9, 0x80, 0xc0, 0x00, 0x00, 0x00});
  return matches;
}

void Install() {
  static bool installed = false;
  if (installed)
    return;
  installed = true;
  if (!Available()) {
    LogWarning("The code of the camera behind the hero does not match, it stays as in the game");
    return;
  }
  Load();
  Memory::VP::InjectHook(focalCall, Focal);
  // the reads take six bytes, a call five
  for (const auto read : {readDolly, readTiltUp, readTiltDown})
    Memory::VP::Nop(read, 6);
  Memory::VP::InjectHook(readDolly, DollyStub, PATCH_CALL);
  Memory::VP::InjectHook(readTiltUp, TiltUpStub, PATCH_CALL);
  Memory::VP::InjectHook(readTiltDown, TiltDownStub, PATCH_CALL);
}

float Distance() { return distance; }
void SetDistance(float times) { Set(distance, times, minDistance, maxDistance); }
float Height() { return height; }
void SetHeight(float metres) { Set(height, metres, -maxHeight, maxHeight); }
float Side() { return side; }
void SetSide(float metres) { Set(side, metres, -maxSide, maxSide); }
bool FreeTilt() { return freeTilt; }

void SetFreeTilt(bool on) {
  Load();
  freeTilt = on;
  Save();
}

void Reset() {
  Load();
  distance = 1.0f;
  height = side = 0.0f;
  freeTilt = false;
  Save();
}

} // namespace FollowCamera
