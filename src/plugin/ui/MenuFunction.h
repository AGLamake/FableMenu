#pragma once
#include <functional>
#include <string>
#include <vector>

// One entry of the new menu: a toggle, a number, a button and so on. Its name,
// hint, note and question are lang.ini keys of [Functions]: <id>, <id>_hint,
// <id>_note, <id>_confirm. The same id is used by the layout, the search, the
// pinned items and the hotkeys.

enum FnFlags : unsigned {
  FnDev = 1,       // only in developer mode
  FnConfirm = 2,   // asks <id>_confirm first
  FnInGame = 4,    // needs a loaded world
  FnPinnable = 8,  // can be pinned to Home
  FnHotkey = 16,   // can get a key
  FnRestart = 32,  // takes effect after a game restart
  FnOnRelease = 64, // a slider acts when it is let go
  FnTyped = 128,   // Ctrl+click types any number, past the ends of the slider
};

enum class FnKind { Toggle, Number, Slider, Choice, Color, Vector, Text, Button, Block };

struct MenuFunction {
  std::string id;
  FnKind kind = FnKind::Button;
  unsigned flags = 0;
  // Number and Slider; a whole step means a whole number
  float min = 0.0f, max = 0.0f, step = 0.0f;
  // min and max that only the game knows
  std::function<void(float &, float &)> range;
  // false greys the row: the hero has nothing to do it with
  std::function<bool()> ready;

  std::function<bool()> getBool;
  std::function<void(bool)> setBool;
  std::function<float()> getNumber;
  std::function<void(float)> setNumber;
  std::function<std::vector<std::string>()> choices;
  std::function<int()> getChoice;
  std::function<void(int)> setChoice;
  // the list of a Choice has just been opened
  std::function<void()> opened;
  // Color: r, g, b from 0 to 1; Vector: x, y, z
  std::function<void(float *)> getFloats;
  std::function<void(const float *)> setFloats;
  std::function<std::string()> getText;
  std::function<void(const std::string &)> setText;
  std::function<void()> run;
  // a button that asks only sometimes: the question for what is chosen now,
  // empty if there is nothing to warn about
  std::function<std::string()> warning;
  // a special block of the layout (id starts with ~), gets the text after ':'
  std::function<void(const std::string &)> draw;
};

inline MenuFunction FnToggle(const char *id, unsigned flags, std::function<bool()> get,
                             std::function<void(bool)> set) {
  MenuFunction fn;
  fn.id = id;
  fn.kind = FnKind::Toggle;
  fn.flags = flags;
  fn.getBool = std::move(get);
  fn.setBool = std::move(set);
  return fn;
}

inline MenuFunction FnNumber(const char *id, unsigned flags, float min, float max, float step,
                             std::function<float()> get, std::function<void(float)> set) {
  MenuFunction fn;
  fn.id = id;
  fn.kind = FnKind::Number;
  fn.flags = flags;
  fn.min = min;
  fn.max = max;
  fn.step = step;
  fn.getNumber = std::move(get);
  fn.setNumber = std::move(set);
  return fn;
}

inline MenuFunction FnSlider(const char *id, unsigned flags, float min, float max, float step,
                             std::function<float()> get, std::function<void(float)> set) {
  MenuFunction fn = FnNumber(id, flags, min, max, step, std::move(get), std::move(set));
  fn.kind = FnKind::Slider;
  return fn;
}

inline MenuFunction FnChoice(const char *id, unsigned flags, std::function<std::vector<std::string>()> choices,
                             std::function<int()> get, std::function<void(int)> set) {
  MenuFunction fn;
  fn.id = id;
  fn.kind = FnKind::Choice;
  fn.flags = flags;
  fn.choices = std::move(choices);
  fn.getChoice = std::move(get);
  fn.setChoice = std::move(set);
  return fn;
}

inline MenuFunction FnColor(const char *id, unsigned flags, std::function<void(float *)> get,
                            std::function<void(const float *)> set) {
  MenuFunction fn;
  fn.id = id;
  fn.kind = FnKind::Color;
  fn.flags = flags;
  fn.getFloats = std::move(get);
  fn.setFloats = std::move(set);
  return fn;
}

inline MenuFunction FnVector(const char *id, unsigned flags, std::function<void(float *)> get,
                             std::function<void(const float *)> set) {
  MenuFunction fn = FnColor(id, flags, std::move(get), std::move(set));
  fn.kind = FnKind::Vector;
  return fn;
}

inline MenuFunction FnText(const char *id, unsigned flags, std::function<std::string()> get,
                           std::function<void(const std::string &)> set) {
  MenuFunction fn;
  fn.id = id;
  fn.kind = FnKind::Text;
  fn.flags = flags;
  fn.getText = std::move(get);
  fn.setText = std::move(set);
  return fn;
}

inline MenuFunction FnButton(const char *id, unsigned flags, std::function<void()> run) {
  MenuFunction fn;
  fn.id = id;
  fn.kind = FnKind::Button;
  fn.flags = flags;
  fn.run = std::move(run);
  return fn;
}

inline MenuFunction FnBlock(const char *id, unsigned flags, std::function<void(const std::string &)> draw) {
  MenuFunction fn;
  fn.id = id;
  fn.kind = FnKind::Block;
  fn.flags = flags;
  fn.draw = std::move(draw);
  return fn;
}

// Whether the item can be used now; a hidden or grey item is not
inline bool IsAvailable(unsigned flags, bool inGame, bool developer) {
  return (!(flags & FnInGame) || inGame) && (!(flags & FnDev) || developer);
}
