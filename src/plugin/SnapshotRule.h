#pragma once

// Waiting for the hero to get to the point he was sent to. In another region
// the game loads it first, the hero stands there only after that.
namespace SnapshotRule {

enum class Step { Wait, Arrived, GiveUp };

// world updates outside a load before the move counts as refused
constexpr int patience = 600;
constexpr float closeEnough = 5.0f;

class Arrival {
public:
  void Start() {
    active = true;
    waited = 0;
  }
  void Cancel() { active = false; }
  bool Active() const { return active; }

  Step Update(bool loading, float distance) {
    if (!active || loading)
      return Step::Wait;
    if (distance <= closeEnough) {
      active = false;
      return Step::Arrived;
    }
    if (++waited < patience)
      return Step::Wait;
    active = false;
    return Step::GiveUp;
  }

private:
  bool active = false;
  int waited = 0;
};

} // namespace SnapshotRule
