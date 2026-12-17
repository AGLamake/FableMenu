#include "Rows.h"
#include "Changes.h"
#include "FunctionKeys.h"
#include "FunctionRegistry.h"
#include "NewMenu.h"
#include "PersistRule.h"
#include "Strings.h"
#include "Theme.h"
#include "Widgets.h"
#include "../menu/MenuCommon.h"
#include "../script/LuaSnippet.h"
#include "../script/api/ApiObjects.h"
#include "../../gui/imgui/imgui_internal.h"
#include <unordered_map>

namespace {

std::string asking;
// "do not ask again" of the question on screen
bool never = false;
// what the player said yes to, with the value chosen before the question
std::function<void()> asked;

// the field being typed in keeps its value until the player is done with it
ImGuiID editing = 0;
float typed[3];
char typedText[512];

// how high the rows were, so the hovered one is lit before it is drawn again
std::unordered_map<ImGuiID, float> heights;

const char *const primary[] = {"apapply", "cspawn", "save", "rengive", "titleset", "orbmake"};

ButtonLook LookOf(const MenuFunction &fn, RowLook look) {
  if (look == RowLook::Small)
    return ButtonLook::Small;
  if (fn.flags & FnConfirm)
    return ButtonLook::Danger;
  for (const char *id : primary)
    if (fn.id == id)
      return ButtonLook::Primary;
  return ButtonLook::Plain;
}

// how long the change lasts, empty if there is nothing to say
const std::string &MarkOf(const MenuFunction &fn) {
  static const std::string none;
  switch (PersistRule::PersistOf(fn.id, SettingsMgr->bRememberToggles)) {
  case PersistRule::Persist::Save: return NewMenuText("NewMenu", "mark_save");
  case PersistRule::Persist::Session: return NewMenuText("NewMenu", "mark_session");
  default: return none;
  }
}

// a dot in the corner of a button that writes to the save
void SaveDot(const MenuFunction &fn) {
  if (PersistRule::PersistOf(fn.id, false) != PersistRule::Persist::Save)
    return;
  const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
  ImGui::GetWindowDrawList()->AddCircleFilled({max.x - 5.0f, min.y + 5.0f}, 2.5f,
                                              ImGui::GetColorU32(ImGuiCol_CheckMark));
}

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
  const std::string &mark = MarkOf(fn);
  if (!mark.empty()) {
    // beside the name when both fit, under it otherwise
    ImGui::SameLine();
    if (ImGui::GetCursorPosX() + ImGui::CalcTextSize(mark.c_str()).x >
        left + width - control - ImGui::GetStyle().ItemSpacing.x)
      ImGui::NewLine();
    ImGui::TextDisabled("%s", mark.c_str());
  }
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
  const std::string id = fn.id;
  const auto done = [id, action] {
    action();
    NewMenu::Used(id);
  };
  if (QuestionOf(fn).empty() || AskSkipped(QuestionKind(fn))) {
    done();
    return;
  }
  asked = done;
  AskConfirm(fn.id);
}

void Flip(const MenuFunction &fn, bool on) {
  // only turning on is asked about
  const MenuFunction *function = &fn;
  if (on) {
    Apply(fn, [function] {
      Changes::Remember(*function);
      function->setBool(true);
    });
  } else {
    Changes::Remember(fn);
    fn.setBool(false);
    NewMenu::Used(fn.id);
  }
}

void Toggle(const MenuFunction &fn, const std::string &name, bool usable, bool hovered) {
  const bool pinnable = (fn.flags & FnPinnable) != 0;
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  Label(fn, name, SwitchWidth() + (pinnable ? PinStarWidth() + gap : 0.0f));
  if (pinnable) {
    // a greyed toggle can still be pinned
    ImGui::EndDisabled();
    if (PinStar("##pinned", NewMenu::IsPinned(fn.id), hovered))
      NewMenu::PinOrUnpin(fn.id);
    ImGui::BeginDisabled(!usable);
    ImGui::SameLine();
  }
  bool on = usable && fn.getBool();
  if (Switch("##v", &on))
    Flip(fn, on);
}

void TileRow(const MenuFunction &fn, const std::string &name, bool usable) {
  const bool toggle = fn.kind == FnKind::Toggle;
  const bool on = toggle && usable && fn.getBool();
  const bool pressed = Tile(name.c_str(), on, {ImGui::CalcItemWidth(), ImGui::GetFontSize() * 3.4f});
  SaveDot(fn);
  if (!pressed)
    return;
  if (toggle)
    Flip(fn, !on);
  else
    Apply(fn, fn.run);
}

void Range(const MenuFunction &fn, bool usable, float &min, float &max) {
  min = fn.min;
  max = fn.max;
  if (usable && fn.range)
    fn.range(min, max);
}

void Number(const MenuFunction &fn, const std::string &name, bool usable, bool labelled) {
  if (labelled)
    Label(fn, name, ImGui::GetFontSize() * 10.0f);
  float min, max;
  Range(fn, usable, min, max);
  float value = usable ? fn.getNumber() : min;
  float result = min;
  if (NumberStepper("##v", &value, fn.step) && InputLimits::Accept(value, min, max, result)) {
    const MenuFunction *function = &fn;
    Apply(fn, [function, result] {
      Changes::Remember(*function);
      function->setNumber(result);
    });
  }
}

// the sky through a day and from evil to good
bool Track(RowLook look, float *value, float min, float max) {
  static const GradientStop day[] = {
      {0.0f, IM_COL32(22, 34, 74, 255)},     {0.18f, IM_COL32(39, 55, 92, 255)},
      {0.27f, IM_COL32(240, 177, 132, 255)}, {0.40f, IM_COL32(143, 196, 222, 255)},
      {0.66f, IM_COL32(143, 196, 222, 255)}, {0.79f, IM_COL32(229, 138, 92, 255)},
      {0.88f, IM_COL32(39, 55, 92, 255)},    {1.0f, IM_COL32(22, 34, 74, 255)}};
  static const GradientStop moral[] = {{0.0f, IM_COL32(156, 47, 37, 255)},
                                       {0.5f, IM_COL32(109, 106, 99, 255)},
                                       {1.0f, IM_COL32(241, 214, 124, 255)}};
  ImGui::SetNextItemWidth(-FLT_MIN);
  if (look == RowLook::Day)
    return GradientSlider("##v", value, min, max, day, IM_ARRAYSIZE(day), 0.9f, 1.45f);
  return GradientSlider("##v", value, min, max, moral, IM_ARRAYSIZE(moral), 0.62f, 1.2f);
}

void Ends(float value) {
  const float width = ImGui::GetContentRegionAvail().x, left = ImGui::GetCursorPosX();
  const std::string &evil = NewMenuText("NewMenu", "moral_evil");
  const std::string &good = NewMenuText("NewMenu", "moral_good");
  char number[32];
  snprintf(number, sizeof(number), "%.0f", value);
  ImGui::TextDisabled("%s", evil.c_str());
  ImGui::SameLine();
  ImGui::SetCursorPosX(left + (width - ImGui::CalcTextSize(number).x) / 2);
  ImGui::TextDisabled("%s", number);
  ImGui::SameLine();
  ImGui::SetCursorPosX(left + width - ImGui::CalcTextSize(good.c_str()).x);
  ImGui::TextDisabled("%s", good.c_str());
}

void Slider(const MenuFunction &fn, const std::string &name, bool usable, RowLook look) {
  const bool plain = look != RowLook::Day && look != RowLook::Moral;
  if (plain)
    Label(fn, name, ImGui::GetFontSize() * 14.0f);
  const char *format = fn.step >= 1.0f ? "%.0f" : fn.step >= 0.1f ? "%.1f" : "%.2f";
  const ImGuiID id = ImGui::GetID("##v");
  float min, max;
  Range(fn, usable, min, max);
  float value = editing == id ? typed[0] : usable ? fn.getNumber() : min;
  // room for the value at its right
  const float number = ImGui::GetFontSize() * 3.5f;
  if (plain)
    ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - number);
  // acts while it is dragged, one with a question when it is let go
  const bool live = !(fn.flags & (FnConfirm | FnOnRelease));
  const bool changed = plain ? FilledSlider("##v", &value, min, max, fn.flags & FnTyped) : Track(look, &value, min, max);
  if (changed && live) {
    Changes::Remember(fn);
    fn.setNumber(value);
    NewMenu::Used(fn.id);
  }
  if (!live) {
    if (ImGui::IsItemActive()) {
      editing = id;
      typed[0] = value;
    } else if (editing == id) {
      editing = 0;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
      const MenuFunction *function = &fn;
      Apply(fn, [function, value] {
        Changes::Remember(*function);
        function->setNumber(value);
      });
    }
  }
  if (plain) {
    ImGui::SameLine();
    ImGui::Text(format, value);
  } else if (look == RowLook::Moral) {
    Ends(value);
  }
}

void Choice(const MenuFunction &fn, const std::string &name, bool usable) {
  // a list with a control of its own
  if (fn.draw && usable) {
    Label(fn, name, ImGui::GetFontSize() * 14.0f);
    fn.draw(std::string());
    return;
  }
  std::vector<std::string> choices = usable ? fn.choices() : std::vector<std::string>();
  int current = usable ? fn.getChoice() : -1;
  // a few short ones are laid side by side
  size_t letters = 0;
  for (const std::string &choice : choices)
    for (const char c : choice)
      letters += (c & 0xC0) != 0x80;
  if (!fn.opened && fn.id != "mlang" && !choices.empty() && choices.size() < 5 && letters < 26) {
    Label(fn, name, SegmentedWidth(choices));
    if (Segmented("##v", choices, &current)) {
      const auto set = fn.setChoice;
      const int chosen = current;
      Apply(fn, [set, chosen] { set(chosen); });
    }
    return;
  }
  Label(fn, name, ImGui::GetFontSize() * 14.0f);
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
  if (ImGui::ColorEdit3("##v", color, ImGuiColorEditFlags_DisplayHex)) {
    fn.setFloats(color);
    NewMenu::Used(fn.id);
  }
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
  Label(fn, name, ImGui::GetFontSize() * 9.0f);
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

void Button(const MenuFunction &fn, const std::string &name, RowLook look) {
  const std::string &note = NewMenuText("Functions", fn.id + "_note");
  const bool pressed = StyledButton(name.c_str(), LookOf(fn, look));
  SaveDot(fn);
  if (pressed)
    Apply(fn, fn.run);
  // a small one and one without its row stand among others
  if (look != RowLook::Row)
    return;
  if (!note.empty())
    ImGui::TextDisabled("%s", note.c_str());
  else if (fn.flags & FnRestart)
    ImGui::TextDisabled("%s", NewMenuText("NewMenu", "restart_needed").c_str());
}

bool Usable(const MenuFunction &fn) {
  return IsAvailable(fn.flags, InGame(), DeveloperMode()) && (!fn.ready || fn.ready());
}

const std::string &NameOf(const MenuFunction &fn) {
  const std::string &shown = NewMenuText("Functions", fn.id);
  return shown.empty() ? fn.id : shown;
}

void Question(const MenuFunction &fn) {
  if (asking != fn.id)
    return;
  const std::string text = QuestionOf(fn);
  if (text.empty())
    CancelConfirm();
  else
    DrawConfirm(fn.id.c_str(), text.c_str(), asked, nullptr, QuestionKind(fn).c_str());
}

// what a script writes to do the same, empty without developer mode
std::string LuaLine(const MenuFunction &fn) {
  return DeveloperMode() ? LuaSnippet::Command(Api::Description(), fn, Api::ItemId) : std::string();
}

// hint, flash and the pin menu of the last item
void Extras(const MenuFunction &fn, const std::string &name) {
  const bool focused = ImGui::GetIO().NavVisible && ImGui::IsItemFocused();
  if (focused || ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
  {
    const std::string &mark = MarkOf(fn), &hint = NewMenuText("Functions", fn.id + "_hint");
    NewMenu::SetHint(name, mark.empty() ? hint : mark + ". " + hint);
  }
  NewMenu::MarkRow(fn.id);

  const bool pinnable = (fn.flags & FnPinnable) != 0;
  const bool changed = Changes::Differs(fn);
  const bool bindable = FunctionKeys::Bindable(fn);
  if (ImGui::IsMouseReleased(ImGuiMouseButton_Right) &&
      ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) &&
      (pinnable || changed || bindable || !LuaLine(fn).empty()))
    ImGui::OpenPopup("##pin");
  if (ImGui::BeginPopup("##pin")) {
    if (pinnable && ImGui::MenuItem(NewMenuText("NewMenu", NewMenu::IsPinned(fn.id) ? "unpin" : "pin").c_str()))
      NewMenu::PinOrUnpin(fn.id);
    if (changed && ImGui::MenuItem(NewMenuText("NewMenu", "changes_back").c_str()))
      Changes::Revert(fn);
    if (bindable) {
      const int key = FunctionKeys::KeyOf(fn.id);
      const std::string label = NewMenuText("NewMenu", "keys_assign") + (key ? " (" + eKeyboardMan::KeyToString(key) + ")" : "");
      if (ImGui::MenuItem(label.c_str()))
        FunctionKeys::Listen(fn.id);
      if (key && ImGui::MenuItem(NewMenuText("NewMenu", "keys_remove").c_str()))
        FunctionKeys::Assign(fn.id, 0);
    }
    const std::string line = LuaLine(fn);
    if (!line.empty() && ImGui::MenuItem(NewMenuText("NewMenu", "copy_lua").c_str()))
      ImGui::SetClipboardText(line.c_str());
    ImGui::EndPopup();
  }
}

void Control(const MenuFunction &fn, const std::string &name, bool usable, RowLook look, bool hovered) {
  if (look == RowLook::Tile) {
    TileRow(fn, name, usable);
    return;
  }
  switch (fn.kind) {
  case FnKind::Toggle:
    Toggle(fn, name, usable, hovered);
    break;
  case FnKind::Number:
    Number(fn, name, usable, look != RowLook::Control);
    break;
  case FnKind::Slider:
    Slider(fn, name, usable, look);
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
    Button(fn, name, look);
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
}

} // namespace

void DrawRow(const MenuFunction &fn, RowLook look) {
  const bool usable = Usable(fn);
  // nothing to say yes to once the world is gone
  if (!usable && asking == fn.id)
    CancelConfirm();
  const std::string &name = NameOf(fn);

  ImGui::PushID(fn.id.c_str());
  // a row has some air around it and is lit under the mouse
  const bool row = look == RowLook::Row && fn.kind != FnKind::Button && fn.kind != FnKind::Block;
  const ImGuiID key = ImGui::GetID("##height");
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float width = ImGui::GetContentRegionAvail().x;
  const float air = row ? 2.0f * (float)(int)(ImGui::GetFontSize() / 8) : 0.0f;
  bool hovered = false;
  if (row) {
    const float side = ImGui::GetStyle().WindowPadding.x / 2;
    const ImVec2 from = {at.x - side, at.y}, to = {at.x + width + side, at.y + heights[key]};
    hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
              ImGui::IsMouseHoveringRect(from, to);
    if (hovered)
      ImGui::GetWindowDrawList()->AddRectFilled(from, to, IM_COL32(255, 255, 255, 11), 7.0f);
  }

  ImGui::BeginGroup();
  if (air > 0.0f)
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + air);
  ImGui::BeginDisabled(!usable);
  Control(fn, name, usable, look, hovered);
  ImGui::EndDisabled();
  if (air > 0.0f) {
    ImGui::SetCursorScreenPos({at.x, ImGui::GetItemRectMax().y + air});
    ImGui::Dummy({0.0f, 0.0f});
  }
  ImGui::EndGroup();
  if (row)
    heights[key] = ImGui::GetItemRectSize().y;

  Extras(fn, name);
  Question(fn);
  ImGui::PopID();
}

void DrawButtons(const std::vector<const MenuFunction *> &buttons, RowLook look) {
  bool first = true;
  for (const MenuFunction *fn : buttons) {
    const bool usable = Usable(*fn);
    if (!usable && asking == fn->id)
      CancelConfirm();
    const std::string &name = NameOf(*fn);
    // one with a note keeps its line
    const bool noted = look == RowLook::Row &&
                       (!NewMenuText("Functions", fn->id + "_note").empty() || (fn->flags & FnRestart));
    if (!first && !noted)
      FlowNext(ButtonWidth(name.c_str(), LookOf(*fn, look)));
    first = noted;
    ImGui::PushID(fn->id.c_str());
    ImGui::BeginGroup();
    ImGui::BeginDisabled(!usable);
    Button(*fn, name, look);
    ImGui::EndDisabled();
    ImGui::EndGroup();
    Extras(*fn, name);
    ImGui::PopID();
  }
  for (const MenuFunction *fn : buttons) {
    ImGui::PushID(fn->id.c_str());
    Question(*fn);
    ImGui::PopID();
  }
}

void DrawButtons(std::initializer_list<const char *> ids) {
  std::vector<const MenuFunction *> buttons;
  for (const char *id : ids)
    if (const MenuFunction *fn = FindFunction(id))
      buttons.push_back(fn);
  DrawButtons(buttons);
}

bool SwitchRow(const std::string &name, const std::string &note, bool *on) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const float side = ImGui::GetStyle().WindowPadding.x / 2;
  const float height = 2 * ImGui::GetTextLineHeight() + 6.0f;
  if (ImGui::IsWindowHovered() &&
      ImGui::IsMouseHoveringRect({at.x - side, at.y}, {at.x + width + side, at.y + height}))
    ImGui::GetWindowDrawList()->AddRectFilled({at.x - side, at.y}, {at.x + width + side, at.y + height},
                                              IM_COL32(255, 255, 255, 11), 7.0f);
  ImGui::BeginGroup();
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {ImGui::GetStyle().ItemSpacing.x, 0.0f});
  ImGui::TextUnformatted(name.c_str());
  ImGui::TextDisabled("%s", note.c_str());
  ImGui::PopStyleVar();
  ImGui::EndGroup();
  ImGui::SameLine();
  // in the middle of the two lines
  ImGui::SetCursorPos({left + width - SwitchWidth(),
                       ImGui::GetCursorPosY() + (2 * ImGui::GetTextLineHeight() - ImGui::GetFrameHeight()) / 2});
  return Switch("##on", on);
}

void RowLabel(const MenuFunction &fn, float control) {
  const std::string &name = NewMenuText("Functions", fn.id);
  Label(fn, name.empty() ? fn.id : name, control);
}

void DrawConfirm(const char *id, const char *text, const std::function<void()> &yes, const char *yesLabel, const char *kind) {
  if (asking != id)
    return;
  const char *key = kind ? kind : id;
  if (AskSkipped(key)) {
    const std::function<void()> action = yes;
    CancelConfirm();
    action();
    return;
  }
  ImGui::PushID(id);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float width = ImGui::GetContentRegionAvail().x, pad = ImGui::GetFontSize() * 0.75f;
  ImDrawList *list = ImGui::GetWindowDrawList();
  // the box is drawn under the question once its height is known
  ImDrawListSplitter splitter;
  splitter.Split(list, 2);
  splitter.SetCurrentChannel(list, 1);
  ImGui::Dummy({0.0f, pad - ImGui::GetStyle().ItemSpacing.y});
  ImGui::Indent(pad);
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width - 2 * pad);
  ImGui::TextUnformatted(text);
  ImGui::PopTextWrapPos();
  NeverAskBox(never);
  if (!yesLabel)
    yesLabel = GetLang().ReadString("Confirm", "confirm_yes", "Yes").c_str();
  if (StyledButton(yesLabel, ButtonLook::Danger,
                   {8 * ImGui::GetFontSize(), 0})) {
    // yes may be the stored action, which the next question replaces
    const std::function<void()> action = yes;
    if (never)
      SkipAsking(key);
    CancelConfirm();
    action();
  }
  ImGui::SameLine();
  if (MenuButton(GetLang().ReadString("Confirm", "confirm_cancel", "Cancel").c_str(),
                    {8 * ImGui::GetFontSize(), 0}))
    CancelConfirm();
  ImGui::Unindent(pad);
  const ImVec2 to = {at.x + width, ImGui::GetItemRectMax().y + pad};
  ImGui::SetCursorScreenPos({at.x, to.y});
  ImGui::Dummy({0.0f, 0.0f});
  splitter.SetCurrentChannel(list, 0);
  list->AddRectFilled(at, to, ImGui::GetColorU32(ThemeColor::dangerFill), 8.0f);
  list->AddRect(at, to, ImGui::GetColorU32(ThemeColor::dangerLine), 8.0f);
  splitter.Merge(list);
  ImGui::PopID();
}

void AskConfirm(const std::string &id) {
  asking = id;
  never = false;
}

std::string QuestionOf(const MenuFunction &fn) {
  if (fn.flags & FnConfirm)
    return NewMenuText("Functions", fn.id + "_confirm");
  return fn.warning ? fn.warning() : std::string();
}

std::string QuestionKind(const MenuFunction &fn) { return fn.warning ? "crash" : fn.id; }

void CancelConfirm() { asking.clear(); }
