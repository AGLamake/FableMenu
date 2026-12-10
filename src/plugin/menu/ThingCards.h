#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>

// The open cards of a list, kept by thing. The game reuses addresses, so a
// thing is told apart by its uid too.
template <typename Window>
class ThingCards {
public:
  struct Card {
    int number = 0;
    Window window;
  };

  // opens the card, or closes an open one
  void Toggle(const void *thing, const Window &window) {
    const Key key = MakeKey(thing);
    if (cards.erase(key))
      return;
    Card card;
    card.number = FreeNumber();
    card.window = window;
    cards.emplace(key, card);
  }

  // closes the cards of things that are not in the list any more
  template <typename Things>
  void Keep(const Things &things) {
    if (cards.empty())
      return;
    std::set<Key> present;
    for (const void *thing : things)
      present.insert(MakeKey(thing));
    for (auto it = cards.begin(); it != cards.end();) {
      if (present.count(it->first))
        ++it;
      else
        it = cards.erase(it);
    }
  }

  // draw(thing, card) returns false to close the card; only after Keep
  template <typename Thing, typename Draw>
  void ForEach(Draw draw) {
    for (auto it = cards.begin(); it != cards.end();) {
      if (draw((Thing *)it->first.first, it->second))
        ++it;
      else
        it = cards.erase(it);
    }
  }

  size_t Count() const { return cards.size(); }

private:
  using Key = std::pair<const void *, uint64_t>;

  static Key MakeKey(const void *thing) {
    uint64_t uid;
    memcpy(&uid, static_cast<const char *>(thing) + 0x18, sizeof(uid));
    return {thing, uid};
  }

  // small numbers are used again, so ImGui does not remember a window for every thing
  int FreeNumber() const {
    std::set<int> used;
    for (const auto &card : cards)
      used.insert(card.second.number);
    int number = 1;
    while (used.count(number))
      ++number;
    return number;
  }

  std::map<Key, Card> cards;
};

// After ### the name does not matter to ImGui, so the window stays the same
// when it changes
inline std::string CardTitle(const std::string &name, const char *list, int number) {
  return name + "###" + list + std::to_string(number);
}
