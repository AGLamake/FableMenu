#pragma once
#include <cstdint>

// CTCContainer keeps std::vector<std::pair<long, CCharString>> at +0xc
struct ContainerEntry {
  int def;
  void *scriptName;
};

struct ContainerList {
  ContainerEntry *begin;
  ContainerEntry *end;
  ContainerEntry *capacity;
};

// -1 if it doesn't look like a list
inline int ContainerCount(const ContainerList &list) {
  const auto begin = reinterpret_cast<uintptr_t>(list.begin);
  const auto end = reinterpret_cast<uintptr_t>(list.end);
  const auto capacity = reinterpret_cast<uintptr_t>(list.capacity);
  if (end < begin || capacity < end || (!begin && end))
    return -1;
  const uintptr_t size = end - begin;
  if (size % sizeof(ContainerEntry) || size / sizeof(ContainerEntry) > 1000)
    return -1;
  return static_cast<int>(size / sizeof(ContainerEntry));
}
