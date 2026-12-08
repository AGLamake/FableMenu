#pragma once
#include <cstring>
#include <map>

// Which weapons particular creatures draw instead of the ones of their kind
namespace WeaponChoice {

inline bool IsRanged(const char *object) {
  return std::strstr(object, "BOW") || std::strstr(object, "_RANGED");
}

inline bool IsShield(const char *object) { return std::strstr(object, "SHIELD") != nullptr; }

// definition indices of the weapons the creature's kind carries, 0 for none
struct Own {
  int melee;
  int ranged;
};

struct Choice {
  const void *kind = nullptr;
  int melee = 0;
  int ranged = 0;
};

class List {
public:
  void Set(const void *creature, const void *kind, bool ranged, int weapon) {
    Choice &choice = m_choices[creature];
    if (choice.kind != kind)
      choice = {kind};
    (ranged ? choice.ranged : choice.melee) = weapon;
  }

  const Choice *Find(const void *creature, const void *kind) const {
    const auto found = m_choices.find(creature);
    return found != m_choices.end() && found->second.kind == kind ? &found->second : nullptr;
  }

  // the weapon to draw when the game asks for the given one
  int Replace(const void *creature, const void *kind, int weapon, const Own &own) const {
    const Choice *choice = Find(creature, kind);
    if (!choice || weapon <= 0)
      return weapon;
    if (weapon == own.ranged && choice->ranged)
      return choice->ranged;
    if (weapon == own.melee && choice->melee)
      return choice->melee;
    return weapon;
  }

  void Remove(const void *creature) { m_choices.erase(creature); }
  void Clear() { m_choices.clear(); }

private:
  std::map<const void *, Choice> m_choices;
};

} // namespace WeaponChoice
