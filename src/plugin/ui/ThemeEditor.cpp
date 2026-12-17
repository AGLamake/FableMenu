#include "ThemeEditor.h"
#include "Strings.h"
#include "Theme.h"
#include "Themes.h"
#include "../Settings.h"
#include "../../gui/gui_impl_dx9.h"
#include <algorithm>

namespace ThemeEditor {
namespace {

using ThemeDraft::Draft;
using Themes::Asset;

const char *const iconNames[] = {"bag",  "cam",  "eye",  "gear",   "hero", "home", "house",  "lua",
                                 "map",  "plus", "scroll", "star", "sun",  "wand", "window"};

bool open = false;
bool asking = false;
// the colors or sizes of the menu are to be set again
bool restyle = false;
Draft draft, saved;
// the folder the draft came from, empty for the standard theme
std::string opened, openedName;
char name[64];
char path[260];
// te_ key of [NewMenu] under the buttons
const char *message = nullptr;
// what the combo that is open has to choose from
std::vector<std::string> choices;

const std::string &Own(const std::string &key) { return NewMenuText("NewMenu", key); }

// a label that keeps its ImGui id in every language
std::string Label(const std::string &key, const char *id) { return Own(key) + "##" + id; }

enum class Change { Looks, Fonts, Files };

void Apply(Change change) {
  Themes::Preview(&draft);
  restyle = true;
  if (change == Change::Fonts)
    GUIImplementationDX9::RequestFontReload();
  else if (change == Change::Files)
    GUIImplementationDX9::RequestThemeReload();
  message = nullptr;
}

void SetName(const std::string &value) {
  snprintf(name, sizeof(name), "%s", value.c_str());
  draft.name = name;
}

void Start(const std::string &folder) {
  draft = Themes::Open(folder);
  opened = draft.name.empty() ? std::string() : folder;
  openedName = draft.name;
  // the themes that come with the menu are copied, not written over
  if (opened.empty())
    SetName(Own("te_new_name"));
  else
    SetName(ThemeDraft::Shipped(opened) ? draft.name + " 2" : draft.name);
  saved = draft;
  asking = false;
  path[0] = 0;
  Apply(Change::Files);
}

void Save() {
  Draft written = draft;
  written.name = ThemeSpec::Trimmed(name);
  if (written.name != openedName)
    written.localNames.clear();
  // a theme keeps its folder while its name stays
  const bool same = !opened.empty() && !ThemeDraft::Shipped(opened) && written.name == openedName;
  const std::string folder = same ? opened : ThemeDraft::FolderName(written.name);
  if (folder.empty()) {
    message = "te_bad_name";
    return;
  }
  if (ThemeDraft::Shipped(folder)) {
    message = "te_shipped";
    return;
  }
  if (Themes::Exists(folder) && ThemeSpec::Lower(folder) != ThemeSpec::Lower(opened)) {
    message = "te_taken";
    return;
  }
  if (const char *error = Themes::Save(written, folder)) {
    message = error;
    return;
  }
  SettingsMgr->sTheme = folder;
  SettingsMgr->SaveTheme();
  // the files are those of the folder from here on
  Start(folder);
  message = "te_saved";
}

void Name() {
  ImGui::SetNextItemWidth(-ImGui::CalcTextSize(Own("te_name").c_str()).x - ImGui::GetStyle().ItemSpacing.x);
  if (ImGui::InputText(Label("te_name", "name").c_str(), name, sizeof(name))) {
    draft.name = name;
    message = nullptr;
  }
}

void Buttons() {
  const bool changed = !ThemeDraft::Same(draft, saved);
  if (ImGui::Button(Label("te_save", "save").c_str()))
    Save();
  ImGui::SameLine();
  if (ImGui::Button(Label("te_revert", "revert").c_str())) {
    draft = saved;
    SetName(saved.name);
    Apply(Change::Files);
  }
  ImGui::SameLine();
  if (ImGui::Button(Label("te_standard", "standard").c_str())) {
    draft.values = ThemeSpec::Theme();
    draft.icons.clear();
    Apply(Change::Files);
  }
  ImGui::SameLine();
  if (ImGui::Button(Label("te_close", "close").c_str())) {
    if (changed)
      asking = true;
    else
      Close();
  }
  if (asking) {
    ImGui::TextWrapped("%s", Own("te_unsaved").c_str());
    if (ImGui::Button(Label("te_discard", "discard").c_str()))
      Close();
    ImGui::SameLine();
    if (ImGui::Button(Label("te_stay", "stay").c_str()))
      asking = false;
  }
  if (message)
    ImGui::TextWrapped("%s", Own(message).c_str());
}

bool ResetButton(bool own) {
  if (!own)
    return false;
  ImGui::SameLine();
  return ImGui::SmallButton("x");
}

void Colors() {
  for (int i = 0; i < ThemeSpec::colorCount; i++) {
    ImGui::PushID(i);
    const bool own = draft.values.hasColor[i];
    float color[4];
    if (own)
      memcpy(color, draft.values.color[i], sizeof(color));
    else {
      using namespace ThemeColor;
      // in the order of ThemeSpec::Color, the accent is the player's own
      const ImVec4 *const shown[] = {&text,  &muted, &panel,      &field,      &raised,      &line,       &track,
                                     &knob,  &chosen, &dangerText, &dangerLine, &dangerHover, &dangerFill};
      const ImVec4 value = i == ThemeSpec::accent ? AccentColor() : *shown[i];
      memcpy(color, &value, sizeof(color));
    }
    if (ImGui::ColorEdit4("##color", color,
                          ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreviewHalf |
                              ImGuiColorEditFlags_AlphaBar)) {
      memcpy(draft.values.color[i], color, sizeof(color));
      draft.values.hasColor[i] = true;
      Apply(Change::Looks);
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(Own(std::string("te_color_") + ThemeSpec::ColorKey(i)).c_str());
    if (ResetButton(own)) {
      draft.values.hasColor[i] = false;
      Apply(Change::Looks);
    }
    ImGui::PopID();
  }
}

void Sizes() {
  for (int i = 0; i < ThemeSpec::sizeCount; i++) {
    const ThemeSpec::SizeInfo &info = ThemeSpec::Info(i);
    const bool font = i <= ThemeSpec::fontClock;
    float &value = draft.values.size[i];
    ImGui::PushID(i);
    ImGui::SetNextItemWidth(ImGui::GetWindowWidth() * 0.4f);
    if (ImGui::SliderFloat(Label(std::string("te_size_") + info.key, "size").c_str(), &value, info.min, info.max,
                           "%.0f")) {
      value = (float)(int)((std::min)((std::max)(value, info.min), info.max) + 0.5f);
      // the atlas is built once, when the slider is let go
      if (!font)
        Apply(Change::Looks);
    }
    if (font && ImGui::IsItemDeactivatedAfterEdit())
      Apply(Change::Fonts);
    if (ResetButton(value != info.standard)) {
      value = info.standard;
      Apply(font ? Change::Fonts : Change::Looks);
    }
    ImGui::PopID();
  }
}

// one file of the theme: from the list or by its path
void File(const std::string &label, std::string &file, Asset asset, const std::string &icon = std::string()) {
  ImGui::PushID(label.c_str());
  ImGui::SetNextItemWidth(ImGui::GetWindowWidth() * 0.55f);
  const std::string shown = file.empty() ? Own("te_built_in") : Themes::ShortName(file);
  if (ImGui::BeginCombo("##file", shown.c_str(), ImGuiComboFlags_HeightLarge)) {
    if (ImGui::IsWindowAppearing())
      choices = Themes::Files(asset, icon);
    if (ImGui::Selectable(Own("te_built_in").c_str(), file.empty())) {
      file.clear();
      Apply(Change::Files);
    }
    for (const std::string &choice : choices) {
      ImGui::PushID(choice.c_str());
      if (ImGui::Selectable(Themes::ShortName(choice).c_str(), choice == file)) {
        if (Themes::Usable(choice, asset)) {
          file = choice;
          Apply(Change::Files);
        } else
          message = "te_bad_file";
      }
      ImGui::PopID();
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  // takes the path typed above the list
  if (ImGui::SmallButton(Label("te_take", "take").c_str())) {
    std::string typed = ThemeSpec::Trimmed(path);
    // as copied from the Explorer
    if (typed.size() > 1 && typed.front() == '"' && typed.back() == '"')
      typed = typed.substr(1, typed.size() - 2);
    if (Themes::Usable(typed, asset)) {
      file = typed;
      Apply(Change::Files);
    } else
      message = "te_bad_file";
  }
  ImGui::SameLine();
  ImGui::TextUnformatted(label.c_str());
  ImGui::PopID();
}

void Files() {
  ImGui::TextWrapped("%s", Own("te_files_hint").c_str());
  ImGui::SetNextItemWidth(-1);
  ImGui::InputText("##path", path, sizeof(path));
  ThemeSpec::Theme &values = draft.values;
  ImGui::Separator();
  File(Own("te_font_text"), values.textFont, Asset::Font);
  File(Own("te_font_button"), values.buttonFont, Asset::Font);
  File(Own("te_font_title"), values.titleFont, Asset::Font);
  ImGui::Separator();
  File(Own("te_logo"), values.logo, Asset::Picture);
  File(Own("te_header"), values.header, Asset::Picture);
  ImGui::Separator();
  for (const char *icon : iconNames) {
    const auto found = draft.icons.find(icon);
    std::string file = found == draft.icons.end() ? std::string() : found->second;
    const std::string before = file;
    File(icon, file, Asset::Icon, icon);
    if (file == before)
      continue;
    if (file.empty())
      draft.icons.erase(icon);
    else
      draft.icons[icon] = file;
    // once more, the map has changed after the choice
    Apply(Change::Files);
  }
}

// the standard look whatever the menu has on
void StandardStyle(ImGuiStyle &style) {
  ImGui::StyleColorsDark(&style);
  style.WindowRounding = style.PopupRounding = 8;
  style.FrameRounding = style.GrabRounding = 7;
  style.ItemSpacing = ImVec2(8, 7);
  style.FramePadding = ImVec2(9, 5);
  style.WindowPadding = ImVec2(12, 10);
}

void Contents() {
  Name();
  Buttons();
  if (!open)
    return;
  ImGui::Separator();
  ImGui::BeginChild("##theme");
  if (ImGui::CollapsingHeader(Label("te_colors", "colors").c_str(), ImGuiTreeNodeFlags_DefaultOpen))
    Colors();
  if (ImGui::CollapsingHeader(Label("te_sizes", "sizes").c_str()))
    Sizes();
  if (ImGui::CollapsingHeader(Label("te_files", "files").c_str()))
    Files();
  ImGui::EndChild();
}

} // namespace

void Open() {
  if (open)
    return;
  open = true;
  message = nullptr;
  Start(SettingsMgr->sTheme);
}

void Close() {
  if (!open)
    return;
  open = false;
  Themes::Preview(nullptr);
  GUIImplementationDX9::RequestThemeReload();
}

void Draw() {
  if (!open)
    return;
  ImGuiStyle &style = ImGui::GetStyle();
  const ImGuiStyle themed = style;
  style = ImGuiStyle();
  StandardStyle(style);
  ImGui::PushFont(EditorFont());

  const float scale = SettingsMgr->fMenuScale;
  ImGui::SetNextWindowSize(ImVec2(460 * scale, 560 * scale), ImGuiCond_FirstUseEver);
  bool stays = true;
  if (ImGui::Begin((Own("te_title") + "###themeeditor").c_str(), &stays, ImGuiWindowFlags_NoCollapse))
    Contents();
  ImGui::End();

  ImGui::PopFont();
  style = themed;
  // the menu takes the changes from the next thing it draws
  if (restyle) {
    restyle = false;
    GUIImplementationDX9::ApplyMenuColor();
  }

  if (!stays) {
    if (ThemeDraft::Same(draft, saved))
      Close();
    else
      asking = true;
  }
}

} // namespace ThemeEditor
