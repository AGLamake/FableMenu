#pragma once
#include "../FunctionRegistry.h"
#include "../Rows.h"
#include "../../menu/MenuCommon.h"
#include "../../../fable/GameAccess.h"

// What the parts of the hero section share. The hero and his components are
// looked up again each time, a loaded save replaces them

template <typename T> T *HeroTC(ETCInterfaceType type) {
  CThing *hero = Game::Hero();
  return hero ? (T *)hero->GetTC(type) : nullptr;
}

inline CTCHeroStats *Stats() { return HeroTC<CTCHeroStats>(TCI_HERO_STATS); }

// ready of a row that needs this component
inline std::function<bool()> Has(ETCInterfaceType type) {
  return [type] { return HeroTC<void>(type) != nullptr; };
}

inline void DrawFunction(const char *id) {
  if (const MenuFunction *fn = FindFunction(id))
    DrawRow(*fn);
}

// the same function with a condition
inline MenuFunction When(std::function<bool()> ready, MenuFunction fn) {
  fn.ready = std::move(ready);
  return fn;
}

// A row whose control is drawn by the function given, at the usual width
inline MenuFunction Picker(const char *id, unsigned flags, std::function<void()> control) {
  return FnBlock(id, flags, [id, control](const std::string &) {
    RowLabel(*FindFunction(id), ImGui::GetFontSize() * 16.0f);
    // the line ends even when the game gives nothing to draw
    ImGui::BeginGroup();
    control();
    ImGui::EndGroup();
  });
}

// get and set of a flag of the menu's own
inline MenuFunction Option(const char *id, unsigned flags, bool *value) {
  return FnToggle(id, flags, [value] { return *value; }, [value](bool on) { *value = on; });
}
