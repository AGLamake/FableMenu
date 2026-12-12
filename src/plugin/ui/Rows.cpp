#include "Rows.h"
#include "NewMenu.h"
#include "Strings.h"
#include "Theme.h"
#include "Widgets.h"
#include "../menu/MenuCommon.h"

namespace {

std::string asking;
// what the player said yes to, with the value chosen before the question
std::function<void()> asked;

// the field being typed in keeps its value until the player is done with it
ImGuiID editing = 0;
float typed[3];
char typedText[512];

// the name and the lines under it, then the cursor at the control
void Label(const MenuFunction &fn, const std::string &name, float control) {
  const float left = ImGui::GetCursorPosX();
  const float width = ImGui::GetContentRegionAvail().x;
  // the name keeps its share of a narrow panel
  control = (std::min)(control, width * 0.55f);
  const std::string &note = NewMenuText("Functions", fn.id + "_note");

  ImGui::BeginGroup();
  ImGui::PushTextWrapPos(left + width - control - ImGui::GetStyle().ItemSpacing.x);
  // the lines under the name stay close to it
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {ImGui::GetStyle().ItemSpacing.x, 0.0f});
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(name.c_str());
  if (!note.empty())
    ImGui::TextDisabled("%s", note.c_str());
  else if (fn.flags & FnRestart)
    ImGui::TextDisabled("%s", NewMenuText("NewMenu", "restart_needed").c_str());
  ImGui::PopStyleVar();
  ImGui::PopTextWrapPos();
  ImGui::EndGroup();

  ImGui::SameLine();
  ImGui::SetCursorPosX(left + width - control);
  ImGui::SetNextItemWidth(control);
}

// Runs the action now, or after the question of the function
void Apply(const MenuFunction &fn, std::function<void()> action) {
  if (!(fn.flags & FnConfirm)) {
    action();
    return;
  }
  asked = std::move(action);
  AskConfirm(fn.id);
}

void Toggle(const MenuFunction &fn, const std::string &name, bool usable) {
  Label(fn, name, SwitchWidth());
  bool on = usable && fn.getBool();
  if (!Switch("##v", &on))
    return;
  // only turning on is asked about
  const auto set = fn.setBool;
  if (on)
    Apply(fn, [set] { set(true); });
  else
    set(false);
}

void Range(const MenuFunction &fn, bool usable, float &min, float &max) {
  min = fn.min;
  max = fn.max;
  if (usable && fn.range)
    fn.range(min, max);
}

void Number(const MenuFunction &fn, const std::string &name, bool usable) {
  Label(fn, name, ImGui::GetFontSize() * 10.0f);
  float min, max;
  Range(fn, usable, min, max);
  float value = usable ? fn.getNumber() : min;
  float result = min;
  if (NumberStepper("##v", &value, fn.step) && InputLimits::Accept(value, min, max, result)) {
    const auto set = fn.setNumber;
    Apply(fn, [set, result] { set(result); });
  }
}

void Slider(const MenuFunction &fn, const std::string &name, bool usable) {
  Label(fn, name, ImGui::GetFontSize() * 14.0f);
  const char *format = fn.step >= 1.0f ? "%.0f" : fn.step >= 0.1f ? "%.1f" : "%.2f";
  const ImGuiID id = ImGui::GetID("##v");
  float min, max;
  Range(fn, usable, min, max);
  float value = editing == id ? typed[0] : usable ? fn.getNumber() : min;
  // room for the value at its right
  const float number = ImGui::GetFontSize() * 3.5f;
  ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - number);
  // acts while it is dragged, one with a question when it is let go
  const bool live = !(fn.flags & (FnConfirm | FnOnRelease));
  if (FilledSlider("##v", &value, min, max) && live)
    fn.setNumber(value);
  if (!live) {
    if (ImGui::IsItemActive()) {
      editing = id;
      typed[0] = value;
    } else if (editing == id) {
      editing = 0;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
      const auto set = fn.setNumber;
      Apply(fn, [set, value] { set(value); });
    }
  }
  ImGui::SameLine();
  ImGui::Text(format, value);
}

void Choice(const MenuFunction &fn, const std::string &name, bool usable) {
  Label(fn, name, ImGui::GetFontSize() * 14.0f);
  std::vector<std::string> choices = usable ? fn.choices() : std::vector<std::string>();
  int current = usable ? fn.getChoice() : -1;
  const bool known = current >= 0 && current < (int)choices.size();
  if (!ImGui::BeginCombo("##v", known ? choices[current].c_str() : ""))
    return;
  if (fn.opened && ImGui::IsWindowAppearing()) {
    fn.opened();
    choices = fn.choices();
    current = fn.getChoice();
  }
  for (int i = 0; i < (int)choices.size(); i++) {
    ImGui::PushID(i);
    if (ImGui::Selectable(choices[i].c_str(), i == current)) {
      const auto set = fn.setChoice;
      Apply(fn, [set, i] { set(i); });
    }
    if (i == current)
      ImGui::SetItemDefaultFocus();
    ImGui::PopID();
  }
  ImGui::EndCombo();
}

void Color(const MenuFunction &fn, const std::string &name, bool usable) {
  Label(fn, name, ImGui::GetFontSize() * 14.0f);
  float color[3] = {};
  if (usable)
    fn.getFloats(color);
  if (ImGui::ColorEdit3("##v", color, ImGuiColorEditFlags_DisplayHex))
    fn.setFloats(color);
}

void Vector(const MenuFunction &fn, const std::string &name, bool usable) {
  Label(fn, name, ImGui::GetFontSize() * 16.0f);
  const ImGuiID id = ImGui::GetID("##v");
  float value[3] = {};
  if (editing == id)
    memcpy(value, typed, sizeof(value));
  else if (usable)
    fn.getFloats(value);
  ImGui::InputFloat3("##v", value, "%.1f");
  if (ImGui::IsItemActive()) {
    editing = id;
    memcpy(typed, value, sizeof(typed));
  } else if (editing == id) {
    editing = 0;
  }
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    const auto set = fn.setFloats;
    const float x = value[0], y = value[1], z = value[2];
    Apply(fn, [set, x, y, z] {
      const float chosen[3] = {x, y, z};
      set(chosen);
    });
  }
}

void Text(const MenuFunction &fn, const std::string &name, bool usable) {
  Label(fn, name, ImGui::GetFontSize() * 14.0f);
  const ImGuiID id = ImGui::GetID("##v");
  char text[sizeof(typedText)] = {};
  if (editing == id)
    memcpy(text, typedText, sizeof(text));
  else if (usable)
    strncpy_s(text, fn.getText().c_str(), _TRUNCATE);
  ImGui::InputText("##v", text, sizeof(text));
  if (ImGui::IsItemActive()) {
    editing = id;
    memcpy(typedText, text, sizeof(typedText));
  } else if (editing == id) {
    editing = 0;
  }
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    const auto set = fn.setText;
    const std::string result = text;
    Apply(fn, [set, result] { set(result); });
  }
}

void Button(const MenuFunction &fn, const std::string &name) {
  const std::string &note = NewMenuText("Functions", fn.id + "_note");
  if (ImGui::Button(name.c_str()))
    Apply(fn, fn.run);
  if (!note.empty())
    ImGui::TextDisabled("%s", note.c_str());
  else if (fn.flags & FnRestart)
    ImGui::TextDisabled("%s", NewMenuText("NewMenu", "restart_needed").c_str());
}

} // namespace

void DrawRow(const MenuFunction &fn) {
  const bool usable = IsAvailable(fn.flags, InGame(), DeveloperMode()) && (!fn.ready || fn.ready());
  // nothing to say yes to once the world is gone
  if (!usable && asking == fn.id)
    CancelConfirm();
  const std::string &shown = NewMenuText("Functions", fn.id);
  const std::string &name = shown.empty() ? fn.id : shown;

  ImGui::PushID(fn.id.c_str());
  ImGui::BeginGroup();
  ImGui::BeginDisabled(!usable);
  switch (fn.kind) {
  case FnKind::Toggle:
    Toggle(fn, name, usable);
    break;
  case FnKind::Number:
    Number(fn, name, usable);
    break;
  case FnKind::Slider:
    Slider(fn, name, usable);
    break;
  case FnKind::Choice:
    Choice(fn, name, usable);
    break;
  case FnKind::Color:
    Color(fn, name, usable);
    break;
  case FnKind::Vector:
    Vector(fn, name, usable);
    break;
  case FnKind::Text:
    Text(fn, name, usable);
    break;
  case FnKind::Button:
    Button(fn, name);
    break;
  case FnKind::Block:
    if (usable)
      fn.draw(std::string());
    else if (fn.id[0] != '~') {
      // a greyed name stays where the row is
      RowLabel(fn, 0.0f);
      ImGui::NewLine();
    }
    break;
  }
  ImGui::EndDisabled();
  ImGui::EndGroup();

  const bool focused = ImGui::GetIO().NavVisible && ImGui::IsItemFocused();
  if (focused || ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    NewMenu::SetHint(name, NewMenuText("Functions", fn.id + "_hint"));
  NewMenu::MarkRow(fn.id);

  if (fn.flags & FnPinnable) {
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Right) &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
      ImGui::OpenPopup("##pin");
    if (ImGui::BeginPopup("##pin")) {
      if (ImGui::MenuItem(NewMenuText("NewMenu", NewMenu::IsPinned(fn.id) ? "unpin" : "pin").c_str()))
        NewMenu::PinOrUnpin(fn.id);
      ImGui::EndPopup();
    }
  }

  if (fn.flags & FnConfirm)
    DrawConfirm(fn.id.c_str(), NewMenuText("Functions", fn.id + "_confirm").c_str(), asked);
  ImGui::PopID();
}

void RowLabel(const MenuFunction &fn, float control) {
  const std::string &name = NewMenuText("Functions", fn.id);
  Label(fn, name.empty() ? fn.id : name, control);
}

void DrawConfirm(const char *id, const char *text, const std::function<void()> &yes) {
  if (asking != id)
    return;
  ImGui::PushID(id);
  ImGui::Indent();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(text);
  ImGui::PopTextWrapPos();
  if (ImGui::Button(GetLang().ReadString("Confirm", "confirm_yes", "Yes").c_str(), {8 * ImGui::GetFontSize(), 0})) {
    // yes may be the stored action, which the next question replaces
    const std::function<void()> action = yes;
    CancelConfirm();
    action();
  }
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("Confirm", "confirm_cancel", "Cancel").c_str(),
                    {8 * ImGui::GetFontSize(), 0}))
    CancelConfirm();
  ImGui::Unindent();
  ImGui::PopID();
}

void AskConfirm(const std::string &id) { asking = id; }

void CancelConfirm() { asking.clear(); }
