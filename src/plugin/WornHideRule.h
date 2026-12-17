#pragma once

// The clothes the hero wears, as the game keeps them in its appearance
// component, and the part of them that is left out while the game builds
// the look. Nothing here talks to the game.
namespace WornHideRule {

// CAppearanceModifierDef::SuitPart of a piece of clothing
enum Part { none, head, torso, hands, legs, feet, partCount = feet };

inline unsigned Bit(int part) { return part >= head && part <= feet ? 1u << (part - 1) : 0; }

// CTCHeroAttachableAppearanceModifiers::CModifierEntry
struct Entry {
  int def;
  unsigned char rendered;
};

// the modifier lists of the component and the index of the clothes among them
const int lists = 3;
const int clothesList = 2;
// not a part, stands for "everything" next to the part bits
const unsigned allBit = 1u << 8;
// more than this is not a list of worn clothes
const int maxEntries = 64;

// what is left out of an entry for the time of one call of the game
enum class Hide {
  // the piece covers nothing
  asAbsent,
  // the piece is not drawn
  asNotRendered
};

// Leaves out the pieces of the chosen parts and brings them back when it goes
// out of scope. PartOf is called with a definition index and gives its Part.
template <class PartOf>
class Blanked {
public:
  Blanked(Entry *first, Entry *last, unsigned mask, PartOf partOf, Hide how) : how(how) {
    if (!first || last < first || last - first > maxEntries)
      return;
    for (Entry *entry = first; entry != last && count < maxEntries; ++entry) {
      if (entry->def <= 0 || !(Bit(partOf(entry->def)) & mask))
        continue;
      hit[count] = entry;
      saved[count++] = how == Hide::asAbsent ? entry->def : entry->rendered;
      if (how == Hide::asAbsent)
        entry->def = 0;
      else
        entry->rendered = 0;
    }
  }
  ~Blanked() {
    for (int i = 0; i < count; ++i) {
      if (how == Hide::asAbsent)
        hit[i]->def = saved[i];
      else
        hit[i]->rendered = static_cast<unsigned char>(saved[i]);
    }
  }
  Blanked(const Blanked &) = delete;
  Blanked &operator=(const Blanked &) = delete;
  int Count() const { return count; }

private:
  Hide how;
  int count = 0;
  Entry *hit[maxEntries];
  int saved[maxEntries];
};

// Takes the pieces of the chosen parts out of the list and puts the list back
// when it goes out of scope. The game counts the hidden body materials of every
// entry, one without a definition crashes it there.
template <class PartOf>
class Removed {
public:
  Removed(Entry *first, Entry *&last, unsigned mask, PartOf partOf) : first(first), last(last) {
    if (!first || last < first || last - first > maxEntries)
      return;
    size = static_cast<int>(last - first);
    Entry *kept = first;
    for (int i = 0; i < size; ++i) {
      saved[i] = first[i];
      if (saved[i].def <= 0 || !(Bit(partOf(saved[i].def)) & mask))
        *kept++ = saved[i];
    }
    last = kept;
  }
  ~Removed() {
    if (size < 0)
      return;
    for (int i = 0; i < size; ++i)
      first[i] = saved[i];
    last = first + size;
  }
  Removed(const Removed &) = delete;
  Removed &operator=(const Removed &) = delete;
  int Count() const { return size < 0 ? 0 : size - static_cast<int>(last - first); }

private:
  Entry *first;
  Entry *&last;
  int size = -1;
  Entry saved[maxEntries];
};

} // namespace WornHideRule
