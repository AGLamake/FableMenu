#include "FunctionKeys.h"
#include "NewMenu.h"
#include "Changes.h"
#include "FunctionRegistry.h"
#include "KeyCapture.h"
#include "Rows.h"
#include "Strings.h"
#include "Widgets.h"
#include "sections/Sections.h"
#include "../KeyAssign.h"
#include "../menu/MenuCommon.h"
#include <mutex>

namespace {

// the functions with a hotkey of their own
const struct {
  const char *id;
  eHotkey hotkey;
} oldHotkeys[] = {
    {"god", HK_HERO_GOD_MODE},      {"inf_hp", HK_INFINITE_HEALTH}, {"inf_will", HK_INFINITE_WILL},
    {"slowmo", HK_SLOWMOTION},      {"jump", HK_HERO_JUMP},         {"sprint", HK_HERO_SPRINT},
    {"enemygod", HK_ENEMY_GOD_MODE}, {"killmode", HK_KILL_MODE},    {"freecam", HK_FREE_CAMERA},
    {"tpcam", HK_TELEPORT_TO_CAMERA}, {"hud", HK_TOGGLE_HUD},       {"save", HK_QUICK_SAVE},
};

// pressed keys come from the window procedure, the rest runs while drawing
std::mutex lock;
KeyAssign::List keys;
bool loaded = false;
std::vector<std::string> pending;

KeyCapture capture;
int staged = 0;
std::string capturing;
// the dangerous function whose question is on screen
std::string asking;
bool never = false;

int *OldVar(const std::string &id) {
  for (const auto &old : oldHotkeys)
    if (id == old.id)
      return &SettingsMgr->iHotkeys[old.hotkey];
  return nullptr;
}

bool Usable(const MenuFunction &fn) {
  return IsAvailable(fn.flags, InGame(), DeveloperMode()) && (!fn.ready || fn.ready());
}

// The file is read once the functions are registered. Call with the lock
void EnsureLoaded() {
  if (loaded)
    return;
  const std::vector<const MenuFunction *> all = AllFunctions();
  if (all.empty())
    return;
  loaded = true;
  keys = KeyAssign::Parse(
      SettingsMgr->sFunctionKeys,
      [](const std::string &id) {
        const MenuFunction *fn = FindFunction(id);
        return fn && FunctionKeys::Bindable(*fn) && !OldVar(id);
      },
      [](int key) { return SettingsMgr->IsHotkeyConflict(key, nullptr); });
}

void Save(const KeyAssign::List &list) {
  SettingsMgr->sFunctionKeys = KeyAssign::Join(list);
  SettingsChanged();
}

void Say(const char *format, const std::string &first, const std::string &second = std::string()) {
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(format, first.c_str(), second.c_str());
}

const std::string &NameOf(const std::string &id) {
  const std::string &name = NewMenuText("Functions", id);
  return name.empty() ? id : name;
}

void Ask(const std::string &id) {
  asking = id;
  never = false;
  // the question needs the mouse
  GetMenu().m_bIsActive = true;
}

// the function itself, once it is allowed
void Do(const MenuFunction &fn, bool turnOn) {
  if (fn.kind == FnKind::Toggle) {
    Changes::Remember(fn);
    fn.setBool(turnOn);
    Notifications->SetNotificationTime(1500);
    Notifications->PushNotification(
        "%s: %s", NameOf(fn.id).c_str(),
        turnOn ? GetLang().ReadString("Hotkeys", "hotkey_on", "On").c_str()
               : GetLang().ReadString("Hotkeys", "hotkey_off", "Off").c_str());
  } else {
    fn.run();
  }
  NewMenu::Used(fn.id);
}

void Press(const std::string &id) {
  const MenuFunction *fn = FindFunction(id);
  if (!fn || !FunctionKeys::Bindable(*fn) || !Usable(*fn))
    return;
  const bool turnOn = fn->kind == FnKind::Toggle ? !fn->getBool() : true;
  // only turning on is asked about
  if (turnOn && !QuestionOf(*fn).empty() && !AskSkipped(QuestionKind(*fn)))
    Ask(id);
  else
    Do(*fn, turnOn);
}

void DrawQuestion() {
  const MenuFunction *fn = asking.empty() ? nullptr : FindFunction(asking);
  const std::string question = fn ? QuestionOf(*fn) : std::string();
  if (question.empty() || !Usable(*fn) || (fn->kind == FnKind::Toggle && fn->getBool())) {
    asking.clear();
    return;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float font = ImGui::GetFontSize();
  ImGui::SetNextWindowPos({screen.x * 0.5f, screen.y * 0.4f}, ImGuiCond_Always, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({font * 24.0f, 0.0f});
  ImGui::SetNextWindowFocus();
  bool open = true;
  if (ImGui::Begin((NameOf(fn->id) + "###keyquestion").c_str(), &open,
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(question.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    NeverAskBox(never);
    if (StyledButton(GetLang().ReadString("Confirm", "confirm_yes", "Yes").c_str(), ButtonLook::Danger,
                     {font * 8.0f, 0.0f})) {
      if (never)
        SkipAsking(QuestionKind(*fn));
      asking.clear();
      Do(*fn, true);
    } else {
      ImGui::SameLine();
      if (MenuButton(GetLang().ReadString("Confirm", "confirm_cancel", "Cancel").c_str(), {font * 8.0f, 0.0f}))
        asking.clear();
    }
  }
  ImGui::End();
  if (!open)
    asking.clear();
}

void DrawListening() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({screen.x * 0.5f, screen.y * 0.08f}, ImGuiCond_Always, {0.5f, 0.0f});
  ImGui::SetNextWindowBgAlpha(0.92f);
  if (ImGui::Begin("###keylisten", nullptr,
                   ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
                       ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs)) {
    ImGui::Text(NewMenuText("NewMenu", "keys_listen").c_str(), NameOf(capturing).c_str());
  }
  ImGui::End();
}

void TakeKey() {
  if (!capture.Active())
    return;
  const eVKKeyCode held = eKeyboardMan::GetLastKey();
  const int key = capture.Poll(held, ImGui::GetFrameCount());
  if (capture.Active())
    return;
  const std::string id = capturing;
  capturing.clear();
  if (key)
    FunctionKeys::Assign(id, key);
}

} // namespace

namespace FunctionKeys {

bool Bindable(const MenuFunction &fn) {
  return (fn.kind == FnKind::Toggle && fn.getBool && fn.setBool) || (fn.kind == FnKind::Button && fn.run);
}

int KeyOf(const std::string &id) {
  if (const int *var = OldVar(id))
    return *var;
  std::lock_guard<std::mutex> guard(lock);
  EnsureLoaded();
  const auto *entry = KeyAssign::Find(keys, id);
  return entry ? entry->second : 0;
}

bool Uses(int key) {
  std::lock_guard<std::mutex> guard(lock);
  return key && KeyAssign::Owner(keys, key);
}

bool Assign(const std::string &id, int key) {
  const MenuFunction *fn = FindFunction(id);
  if (!fn || !Bindable(*fn))
    return false;
  if (int *var = OldVar(id)) {
    if (key && SettingsMgr->IsHotkeyConflict(key, var)) {
      Say(GetLang().ReadString("Keys", "keys_in_use", "%s is already in use!").c_str(), eKeyboardMan::KeyToString(key));
      return false;
    }
    *var = key;
    SettingsChanged();
    return true;
  }
  // the keys of the menu, the camera and the old hotkeys
  if (key && SettingsMgr->IsHotkeyConflict(key, nullptr)) {
    Say(GetLang().ReadString("Keys", "keys_in_use", "%s is already in use!").c_str(), eKeyboardMan::KeyToString(key));
    return false;
  }
  KeyAssign::List list;
  {
    std::lock_guard<std::mutex> guard(lock);
    EnsureLoaded();
    if (!KeyAssign::Assign(keys, id, key)) {
      const auto *owner = KeyAssign::Owner(keys, key);
      const std::string who = owner ? NameOf(owner->first) : std::string();
      Say(NewMenuText("NewMenu", "keys_taken_by").c_str(), eKeyboardMan::KeyToString(key), who);
      return false;
    }
    list = keys;
  }
  Save(list);
  return true;
}

void Listen(const std::string &id) {
  const MenuFunction *fn = FindFunction(id);
  if (!fn || !Bindable(*fn))
    return;
  // the old window may be waiting too
  GetMenu().m_bPressingKey = false;
  CancelKeyCapture();
  capturing = id;
  capture.Start(&staged, ImGui::GetFrameCount());
  if (!capture.Active())
    capturing.clear();
}

void Cancel() {
  capture.Cancel();
  capturing.clear();
}

bool Capturing() { return capture.Active(); }

void ClearAll() {
  {
    std::lock_guard<std::mutex> guard(lock);
    keys.clear();
    loaded = true;
    pending.clear();
  }
  SettingsMgr->sFunctionKeys.clear();
  SettingsChanged();
}

void OnKey(int key) {
  std::lock_guard<std::mutex> guard(lock);
  EnsureLoaded();
  const auto *owner = KeyAssign::Owner(keys, key);
  if (owner && pending.size() < 8)
    pending.push_back(owner->first);
}

void Update(bool menuOpen) {
  std::vector<std::string> pressed;
  {
    std::lock_guard<std::mutex> guard(lock);
    pressed.swap(pending);
  }
  if (!menuOpen) {
    Cancel();
    asking.clear();
  }
  if (!InGame())
    pressed.clear();
  for (const std::string &id : pressed)
    Press(id);
  if (!menuOpen)
    return;
  TakeKey();
  if (capture.Active())
    DrawListening();
  DrawQuestion();
}

void DrawList() {
  KeyAssign::List list;
  {
    std::lock_guard<std::mutex> guard(lock);
    EnsureLoaded();
    list = keys;
  }
  const float font = ImGui::GetFontSize(), side = ImGui::GetFrameHeight();
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const float field = (std::min)(font * 11.0f, width * 0.45f);
  for (const auto &entry : list) {
    ImGui::PushID(entry.first.c_str());
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(left + width - field - side - ImGui::GetStyle().ItemSpacing.x * 2);
    ImGui::TextUnformatted(NameOf(entry.first).c_str());
    ImGui::PopTextWrapPos();
    ImGui::SameLine();
    ImGui::SetCursorPosX(left + width - field - side - ImGui::GetStyle().ItemSpacing.x);
    // the multiplication sign
    const bool clear = MenuButton("\xC3\x97", {side, side});
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("%s", GetLang().ReadString("Keys", "keys_clear", "Clear").c_str());
    ImGui::SameLine();
    const bool waiting = capture.Active() && capturing == entry.first;
    const std::string text = waiting ? GetLang().ReadString("Keys", "keys_press_key", "Press a key!")
                                     : eKeyboardMan::KeyToString(entry.second);
    if (waiting)
      ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
    const bool change = MenuButton((text + "###key").c_str(), {field, 0.0f});
    if (waiting)
      ImGui::PopStyleColor();
    ImGui::PopID();
    if (clear)
      Assign(entry.first, 0);
    else if (change)
      Listen(entry.first);
  }

  // one more function: pick it, then press its key
  ImGui::SetNextItemWidth(font * 16.0f);
  if (ImGui::BeginCombo("##addkey", NewMenuText("NewMenu", "keys_add").c_str())) {
    for (const MenuFunction *fn : AllFunctions()) {
      if (!Bindable(*fn) || OldVar(fn->id) || KeyAssign::Find(list, fn->id) ||
          !IsAvailable(fn->flags & ~FnInGame, true, DeveloperMode()))
        continue;
      if (ImGui::Selectable((NameOf(fn->id) + "##" + fn->id).c_str()))
        Listen(fn->id);
    }
    ImGui::EndCombo();
  }
}

} // namespace FunctionKeys
