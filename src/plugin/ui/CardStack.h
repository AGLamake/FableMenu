#pragma once
#include <algorithm>
#include <functional>
#include <vector>

// The open cards of chosen things, one under another at the edge of the screen

struct Card {
  // the uid of the thing, stays the same while it is in the world
  unsigned long long key = 0;
  int kind = 0;
  // by the player
  bool collapsed = false;
  // dragged away from the column
  bool moved = false;
  // cut to its header so the column fits the screen
  bool squeezed = false;
  float x = 0, y = 0;
  int tab = 0;
  // when it was last opened, the oldest give way first
  unsigned used = 0;
};

class CardStack {
public:
  // a card that is already open goes to the end of the column
  Card &Open(unsigned long long key, int kind) {
    Card card;
    if (Card *found = Find(key)) {
      card = *found;
      Close(key);
    }
    card.key = key;
    card.kind = kind;
    card.collapsed = false;
    card.used = ++clock;
    cards.push_back(card);
    return cards.back();
  }

  // opens a collapsed card where it is
  void Expand(unsigned long long key) {
    if (Card *card = Find(key)) {
      card->collapsed = false;
      card->used = ++clock;
    }
  }

  Card *Find(unsigned long long key) {
    for (Card &card : cards)
      if (card.key == key)
        return &card;
    return nullptr;
  }

  void Close(unsigned long long key) {
    Prune([key](const Card &card) { return card.key != key; });
  }

  template <class Alive> void Prune(Alive alive) {
    cards.erase(std::remove_if(cards.begin(), cards.end(), [&](const Card &card) { return !alive(card); }),
                cards.end());
  }

  void Clear() { cards.clear(); }

  // height is that of an expanded card
  void Layout(float right, float top, float bottom, float width, float headerHeight,
              const std::function<float(const Card &)> &height) {
    std::vector<float> sizes(cards.size(), 0.0f);
    std::vector<size_t> open;
    float total = 0;
    for (size_t i = 0; i < cards.size(); ++i) {
      Card &card = cards[i];
      card.squeezed = false;
      if (card.moved)
        continue;
      sizes[i] = card.collapsed ? headerHeight : height(card);
      total += sizes[i];
      if (!card.collapsed)
        open.push_back(i);
    }
    std::sort(open.begin(), open.end(), [this](size_t a, size_t b) { return cards[a].used < cards[b].used; });
    // the one opened last stays
    for (size_t i = 0; i + 1 < open.size() && total > bottom - top; ++i) {
      cards[open[i]].squeezed = true;
      total -= sizes[open[i]] - headerHeight;
      sizes[open[i]] = headerHeight;
    }
    float y = top;
    for (size_t i = 0; i < cards.size(); ++i) {
      Card &card = cards[i];
      if (card.moved)
        continue;
      card.x = right - width;
      card.y = (std::max)(top, (std::min)(y, bottom - headerHeight));
      y += sizes[i];
    }
  }

  const std::vector<Card> &Cards() const { return cards; }

private:
  std::vector<Card> cards;
  unsigned clock = 0;
};
