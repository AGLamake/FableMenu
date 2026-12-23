#include "HeapCheck.h"

#include "../gui/log.h"
#include <Windows.h>
#include <atomic>

namespace HeapCheck {
namespace {

std::atomic<bool> found{false};

struct Damage {
  void *heap;
  PROCESS_HEAP_ENTRY last[4];
  unsigned int bytes[4][16];
};

bool Valid(HANDLE heap) {
  __try {
    return HeapValidate(heap, 0, nullptr) != 0;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

void Walk(HANDLE heap, Damage &damage) {
  __try {
    PROCESS_HEAP_ENTRY entry{};
    while (HeapWalk(heap, &entry)) {
      for (int i = 3; i > 0; --i)
        damage.last[i] = damage.last[i - 1];
      damage.last[0] = entry;
    }
  } __except (EXCEPTION_EXECUTE_HANDLER) {
  }
  for (int i = 0; i < 4; ++i) {
    __try {
      const auto *from = static_cast<const unsigned int *>(damage.last[i].lpData);
      for (int j = 0; from && j < 16; ++j)
        damage.bytes[i][j] = from[j];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
  }
}

} // namespace

void Now(const char *where) {
  if (found)
    return;
  static std::atomic<const char *> lastGood{"start"};
  HANDLE heaps[64];
  const DWORD count = GetProcessHeaps(64, heaps);
  for (DWORD i = 0; i < count && i < 64; ++i) {
    if (Valid(heaps[i]))
      continue;
    if (found.exchange(true))
      return;
    LogWarning("Heap %p is damaged at %s, was good at %s", heaps[i], where, lastGood.load());
    static Damage damage;
    Walk(heaps[i], damage);
    for (int k = 0; k < 4; ++k) {
      const auto &entry = damage.last[k];
      const auto *b = damage.bytes[k];
      LogWarning("Block -%d: %p size %u flags %x", k, entry.lpData, (unsigned int)entry.cbData,
                 (unsigned int)entry.wFlags);
      LogWarning("  %08X %08X %08X %08X %08X %08X %08X %08X", b[0], b[1], b[2], b[3], b[4], b[5],
                 b[6], b[7]);
      LogWarning("  %08X %08X %08X %08X %08X %08X %08X %08X", b[8], b[9], b[10], b[11], b[12],
                 b[13], b[14], b[15]);
    }
    return;
  }
  lastGood = where;
}

void Sometimes(const char *where) {
  static DWORD last = 0;
  const DWORD now = GetTickCount();
  if (found || now - last < 300)
    return;
  last = now;
  Now(where);
}

} // namespace HeapCheck
