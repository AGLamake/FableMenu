#pragma once

// Waiting for the key of one setting. A held key is given to Poll as its virtual
// key code, 0 for none
class KeyCapture {
public:
  void Start(int *var, int frame) {
    // the key just taken can press the button of the field again
    if (frame <= done + 3)
      return;
    target = var;
    armed = false;
    polled = frame;
  }

  // The chosen key, once; Esc gives up. Target tells whose it is, ask before
  int Poll(int key, int frame) {
    if (!target)
      return 0;
    polled = frame;
    // codes below backspace are mouse buttons
    const bool keyboard = key >= 8 && key < 254;
    // what opened the field has to be let go first
    if (!armed || !keyboard) {
      armed = armed || !keyboard;
      return 0;
    }
    target = nullptr;
    done = frame;
    return key == 27 ? 0 : key;
  }

  // Cancels if the page was not on screen for a frame
  void Expire(int frame) {
    if (frame > polled + 1)
      Cancel();
  }

  void Cancel() { target = nullptr; }
  bool Active() const { return target != nullptr; }
  int *Target() const { return target; }

private:
  int *target = nullptr;
  bool armed = false;
  int polled = 0;
  int done = -10;
};
