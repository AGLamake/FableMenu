#include "Changes.h"
#include "FunctionRegistry.h"
#include "Strings.h"
#include "Widgets.h"
#include "../ChangeLog.h"
#include "../menu/MenuCommon.h"

namespace {

ChangeLog::Log changes;
bool shown = false;

bool Tracked(const MenuFunction &fn) {
  switch (fn.kind) {
  case FnKind::Toggle:
    return fn.getBool && fn.setBool;
  case FnKind::Number:
  case FnKind::Slider:
    return fn.getNumber && fn.setNumber;
  default:
    return false;
  }
}

bool Usable(const MenuFunction &fn) {
  return IsAvailable(fn.flags, InGame(), DeveloperMode()) && (!fn.ready || fn.ready());
}

float Current(const MenuFunction &fn) {
  if (fn.kind == FnKind::Toggle)
    return fn.getBool() ? 1.0f : 0.0f;
  return fn.getNumber();
}

void Sync() { changes.Sync(ChangeLog::Worlds().load()); }

// what is left to put back: nothing for a function that is gone or is as it was
std::vector<const MenuFunction *> Listed() {
  Sync();
  std::vector<const MenuFunction *> list;
  std::vector<std::string> done;
  for (const ChangeLog::Entry &entry : changes.All()) {
    const MenuFunction *fn = FindFunction(entry.id);
    if (!fn || !Tracked(*fn)) {
      done.push_back(entry.id);
      continue;
    }
    if (!Usable(*fn))
      continue;
    if (ChangeLog::Same(entry.was, Current(*fn)))
      done.push_back(entry.id);
    else
      list.push_back(fn);
  }
  for (const std::string &id : done)
    changes.Forget(id);
  return list;
}

std::string Shown(const MenuFunction &fn, float value) {
  if (fn.kind == FnKind::Toggle)
    return NewMenuText("NewMenu", value != 0.0f ? "changes_on" : "changes_off");
  char text[32];
  snprintf(text, sizeof(text), "%.4g", value);
  return text;
}

} // namespace

namespace Changes {

void Remember(const MenuFunction &fn) {
  if (!Tracked(fn) || !Usable(fn))
    return;
  Sync();
  changes.Remember(fn.id, Current(fn));
}

bool Differs(const MenuFunction &fn) {
  if (!Tracked(fn) || !Usable(fn))
    return false;
  Sync();
  const ChangeLog::Entry *entry = changes.Find(fn.id);
  return entry && !ChangeLog::Same(entry->was, Current(fn));
}

void Revert(const MenuFunction &fn) {
  if (!Tracked(fn) || !Usable(fn))
    return;
  Sync();
  const ChangeLog::Entry *entry = changes.Find(fn.id);
  if (!entry)
    return;
  const float was = entry->was;
  changes.Forget(fn.id);
  if (fn.kind == FnKind::Toggle) {
    fn.setBool(was != 0.0f);
    return;
  }
  float min = fn.min, max = fn.max;
  if (fn.range)
    fn.range(min, max);
  fn.setNumber(max > min ? (std::min)((std::max)(was, min), max) : was);
}

} // namespace Changes

void ToggleChangesWindow() { shown = !shown; }

void DrawChangesWindow() {
  if (!shown)
    return;
  const float font = ImGui::GetFontSize();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowSize({(std::min)(font * 40.0f, screen.x * 0.9f), (std::min)(font * 28.0f, screen.y * 0.9f)},
                           ImGuiCond_Once);
  ImGui::SetNextWindowPos({screen.x * 0.5f, screen.y * 0.5f}, ImGuiCond_Once, {0.5f, 0.5f});
  if (!ImGui::Begin((NewMenuText("NewMenu", "changes") + "###changes").c_str(), &shown,
                    ImGuiWindowFlags_NoSavedSettings)) {
    ImGui::End();
    return;
  }
  const std::vector<const MenuFunction *> list = Listed();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", NewMenuText("NewMenu", list.empty() ? "changes_none" : "changes_intro").c_str());
  ImGui::PopTextWrapPos();

  const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
  if (ImGui::BeginTable("##changes", 4,
                        ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, {0, -footer})) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(NewMenuText("NewMenu", "moved_function").c_str());
    ImGui::TableSetupColumn(NewMenuText("NewMenu", "moved_was").c_str(), ImGuiTableColumnFlags_WidthFixed, font * 6.0f);
    ImGui::TableSetupColumn(NewMenuText("NewMenu", "moved_now").c_str(), ImGuiTableColumnFlags_WidthFixed, font * 6.0f);
    ImGui::TableSetupColumn("##revert", ImGuiTableColumnFlags_WidthFixed, font * 9.0f);
    ImGui::TableHeadersRow();
    // a revert may drop the row, so only one is done per frame
    const MenuFunction *back = nullptr;
    for (const MenuFunction *fn : list) {
      const ChangeLog::Entry *entry = changes.Find(fn->id);
      if (!entry)
        continue;
      ImGui::PushID(fn->id.c_str());
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextWrapped("%s", NewMenuText("Functions", fn->id).c_str());
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(Shown(*fn, entry->was).c_str());
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(Shown(*fn, Current(*fn)).c_str());
      ImGui::TableNextColumn();
      if (ImGui::SmallButton(NewMenuText("NewMenu", "changes_revert").c_str()))
        back = fn;
      ImGui::PopID();
    }
    ImGui::EndTable();
    if (back)
      Changes::Revert(*back);
  }
  ImGui::BeginDisabled(list.empty());
  if (MenuButton(NewMenuText("NewMenu", "home_revert").c_str()))
    for (const MenuFunction *fn : list)
      Changes::Revert(*fn);
  ImGui::EndDisabled();
  ImGui::End();
}
