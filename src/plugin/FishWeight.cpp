#include "FishWeight.h"
#include "../utils/MemoryMgr.h"
#include <atomic>

namespace {

std::atomic<bool> enabled{false};
std::atomic<int> chosen{100};
uintptr_t gameRound = 0;

// the fish keeps the weight as a number with a fraction too
int __cdecl CaughtWeight(char *fish, int weight) {
  if (!enabled)
    return weight;
  weight = chosen;
  *reinterpret_cast<float *>(fish + 0x14) = static_cast<float>(weight);
  return weight;
}

// takes the place of the rounding of the weight, ebp is the fish there
__declspec(naked) void CaughtWeightStub() {
  __asm {
    call dword ptr [gameRound]
    push eax
    push ebp
    call CaughtWeight
    add esp, 8
    ret
  }
}

void Install() {
  static bool installed = false;
  if (installed)
    return;
  installed = true;
  Memory::ReadCall(0x7B1E3D, gameRound);
  Memory::VP::InjectHook(0x7B1E3D, CaughtWeightStub);
}

} // namespace

bool FishWeight::Supported() {
  // the code is checked before the patch changes the call
  static const bool matches = Memory::MemEquals(0x7B1D05, {0x8B, 0x68, 0x04}) &&
                              Memory::MemEquals(0x7B1E3A, {0xD9, 0x45, 0x14, 0xE8});
  return matches;
}

bool FishWeight::Enabled() { return enabled; }

void FishWeight::SetEnabled(bool on) {
  if (on && Supported())
    Install();
  enabled = on && Supported();
}

int FishWeight::Weight() { return chosen; }
void FishWeight::SetWeight(int weight) { chosen = weight; }
