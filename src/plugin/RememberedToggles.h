#pragma once

// A toggle that was never saved is left to the game.
enum { TOGGLE_NOT_SAVED = -1 };

// Display toggles (HUD, minimap) are also switched by the game itself, so a
// saved value only hides them again and never forces them back on.
inline bool ShouldApplyToggle(int saved, bool onlyOff) {
  if (saved == TOGGLE_NOT_SAVED) return false;
  return saved == 0 || !onlyOff;
}

// Tells when saved toggles should be applied: once the world is ready, and
// again after every load, since a load can reset game globals.
class eToggleApplyGate {
public:
  bool Update(bool inWorld, bool loading) {
    if (!inWorld || loading) {
      applied = false;
      return false;
    }
    if (applied) return false;
    applied = true;
    return true;
  }

private:
  bool applied = false;
};
