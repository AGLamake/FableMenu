#pragma once
#include <atomic>
#include <cstdint>

// Particle effects shown in place of others. The menu changes the table while
// the game reads it from its update, so each pair is one atomic value.
class EffectSwaps {
public:
  static const int size = 16;

  EffectSwaps() { Clear(); }

  // the effect to create instead of this one
  int Find(int from) const {
    for (const auto &slot : slots) {
      const uint64_t pair = slot.load(std::memory_order_relaxed);
      if (pair && From(pair) == from)
        return To(pair);
    }
    return from;
  }

  // to == from or to <= 0 removes the swap; false when the table is full
  bool Set(int from, int to) {
    if (from <= 0)
      return false;
    const uint64_t pair = to > 0 && to != from ? Pack(from, to) : 0;
    int freeSlot = -1;
    for (int i = 0; i < size; ++i) {
      const uint64_t old = slots[i].load(std::memory_order_relaxed);
      if (old && From(old) == from) {
        slots[i].store(pair, std::memory_order_relaxed);
        return true;
      }
      if (!old && freeSlot < 0)
        freeSlot = i;
    }
    if (!pair)
      return true;
    if (freeSlot < 0)
      return false;
    slots[freeSlot].store(pair, std::memory_order_relaxed);
    return true;
  }

  bool Get(int index, int &from, int &to) const {
    const uint64_t pair = slots[index].load(std::memory_order_relaxed);
    if (!pair)
      return false;
    from = From(pair);
    to = To(pair);
    return true;
  }

  int Count() const {
    int count = 0;
    for (const auto &slot : slots)
      count += slot.load(std::memory_order_relaxed) != 0;
    return count;
  }

  void Clear() {
    for (auto &slot : slots)
      slot.store(0, std::memory_order_relaxed);
  }

private:
  static uint64_t Pack(int from, int to) {
    return static_cast<uint64_t>(static_cast<uint32_t>(from)) << 32 | static_cast<uint32_t>(to);
  }
  static int From(uint64_t pair) { return static_cast<int>(pair >> 32); }
  static int To(uint64_t pair) { return static_cast<int>(pair & 0xffffffff); }

  std::atomic<uint64_t> slots[size];
};

// The last different effects the game created, oldest replaced first
class RecentEffects {
public:
  static const int size = 24;

  RecentEffects() { Clear(); }

  void Note(int effect) {
    if (effect <= 0)
      return;
    for (const auto &slot : slots) {
      if (slot.load(std::memory_order_relaxed) == effect)
        return;
    }
    const int index = next.load(std::memory_order_relaxed);
    slots[index].store(effect, std::memory_order_relaxed);
    next.store((index + 1) % size, std::memory_order_relaxed);
  }

  // 0 for an empty slot
  int Get(int index) const { return slots[index].load(std::memory_order_relaxed); }

  void Clear() {
    for (auto &slot : slots)
      slot.store(0, std::memory_order_relaxed);
    next.store(0, std::memory_order_relaxed);
  }

private:
  std::atomic<int> slots[size];
  std::atomic<int> next;
};
