#pragma once

// one slot of CDefinitionManager's table
struct DefEntry {
  int unk;
  int name; // CDefString
  int unk2;
  const void *def; // null until the game needs it
};

inline const DefEntry *FindDefEntry(const DefEntry *const *begin, const DefEntry *const *end, const void *def)
{
  if (!def) return nullptr;
  for (; begin != end; ++begin) {
    if (*begin && (*begin)->def == def) return *begin;
  }
  return nullptr;
}
