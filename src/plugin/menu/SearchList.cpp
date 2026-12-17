#include "SearchList.h"
#include "../Favorites.h"
#include "../Settings.h"
#include "../ui/Widgets.h"

namespace {

// only one list is open at a time
SearchFilter filter;

// What Enter takes: the row with that very name, or the only one left
const SearchRow *EnteredRow(const std::vector<const SearchRow *> &shown, const std::string &lowered) {
  for (const SearchRow *row : shown)
    if (ToLowerUTF8(row->value.c_str()) == lowered || row->search == lowered)
      return row;
  return shown.size() == 1 ? shown[0] : nullptr;
}

std::string Trimmed(const std::string &text) {
  const size_t begin = text.find_first_not_of(" \t");
  return begin == std::string::npos ? "" : text.substr(begin, text.find_last_not_of(" \t") - begin + 1);
}

bool DrawPopup(const SearchRows &rows, int current, SearchPick &pick, bool manual, const char *favorites) {
  const bool opened = ImGui::IsWindowAppearing();
  if (opened) {
    filter.Clear();
    ImGui::SetKeyboardFocusHere();
  }
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool entered = filter.DrawHint("##search", manual
      ? GetLang().ReadString("Lists", "list_search_manual", "Search or type a name").c_str()
      : GetLang().ReadString("Lists", "list_search", "Search").c_str());
  const std::string text = Trimmed(filter.Text());

  std::vector<const SearchRow *> shown;
  float widest = 0;
  for (const SearchRow &row : rows) {
    // of all the rows, or the popup would change its width while typing
    widest = (std::max)(widest, ImGui::CalcTextSize(row.shown.c_str()).x);
    if (filter.Pass(row.search) && !(row.crashes && HideCrashing()))
      shown.push_back(&row);
  }
  // a row with no name, as the game's choice, keeps its place above them
  if (favorites)
    std::stable_partition(shown.begin(), shown.end(), [favorites](const SearchRow *row) {
      return row->value.empty() || Favorites::Has(favorites, row->value);
    });
  int selected = -1;
  for (int i = 0; i < (int)shown.size(); i++)
    if (shown[i]->id == current)
      selected = i;

  const SearchRow *chosen = entered && !text.empty() ? EnteredRow(shown, ToLowerUTF8(text.c_str())) : nullptr;
  bool typed = manual && entered && !text.empty() && !chosen;
  if (manual && !text.empty()) {
    const auto line = FormatText(GetLang().ReadString("Lists", "list_use_typed", "Use as typed: %s").c_str(),
                                 text.c_str()) + "###typed";
    if (ImGui::Selectable(line.c_str()))
      typed = true;
  }

  const ImGuiStyle &style = ImGui::GetStyle();
  const float line = ImGui::GetTextLineHeightWithSpacing();
  const int lines = (std::max)(1, (std::min)((int)shown.size(), 16));
  const float star = favorites ? ImGui::GetFontSize() * 1.2f + style.ItemSpacing.x : 0.0f;
  const float width = (std::min)(widest + star + style.ScrollbarSize + style.ItemSpacing.x,
                                 ImGui::GetIO().DisplaySize.x * 0.8f);
  ImGui::BeginChild("##rows", {(std::max)(width, ImGui::GetContentRegionAvail().x), lines * line});
  if (opened && selected > 0)
    ImGui::SetScrollY(line * (selected - lines / 2));
  ImGuiListClipper clipper;
  clipper.Begin((int)shown.size());
  while (clipper.Step()) {
    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
      const SearchRow &row = *shown[i];
      ImGui::PushID(i);
      if (favorites) {
        FavoriteStar(favorites, row.value, ImGui::GetTextLineHeight());
        ImGui::SameLine();
      }
      if (row.crashes)
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.45f, 0.45f, 1.f));
      if (ImGui::Selectable(row.shown.c_str(), i == selected))
        chosen = &row;
      if (row.crashes)
        ImGui::PopStyleColor();
      ImGui::PopID();
    }
  }
  ImGui::EndChild();

  if (!chosen && !typed)
    return false;
  pick.typed = !chosen;
  pick.id = chosen ? chosen->id : -1;
  pick.value = chosen ? chosen->value : text;
  // the rows are in a child window, that does not close the popup by itself
  ImGui::CloseCurrentPopup();
  return true;
}

} // namespace

bool HideCrashing() { return !SettingsMgr->bShowCrashing && !SettingsMgr->bOldMenu; }

void AddSearchRow(SearchRows &rows, int id, const std::string &name, const std::string &value, bool crashes) {
  const std::string shown = value.empty() || value == name ? name : name + " [" + value + "]";
  rows.push_back({id, value, shown, ToLowerUTF8(shown.c_str()), crashes});
}

void AddSearchRows(SearchRows &rows, const std::map<std::string, Translation> &dir, bool crashing) {
  const size_t first = rows.size();
  for (const auto &entry : dir) {
    int id = 0;
    const bool crashes = entry.second.crash == "1";
    if (EntryId(entry.first, id) && (crashing || !crashes))
      AddSearchRow(rows, id, entry.second.translate, entry.second.original, crashes);
  }
  std::sort(rows.begin() + first, rows.end(),
            [](const SearchRow &a, const SearchRow &b) { return a.search < b.search; });
}

bool SearchCombo(const char *label, const std::string &preview, const SearchRows &rows, int current,
                 SearchPick &pick, bool manual, int flags, const char *favorites) {
  if (!ImGui::BeginCombo(label, preview.c_str(), flags | ImGuiComboFlags_HeightLargest))
    return false;
  const bool picked = DrawPopup(rows, current, pick, manual, favorites);
  ImGui::EndCombo();
  return picked;
}

bool SearchCombo(const char *label, const std::string &preview, const std::function<void(SearchRows &)> &fill,
                 int current, SearchPick &pick, bool manual, int flags, const char *favorites) {
  if (!ImGui::BeginCombo(label, preview.c_str(), flags | ImGuiComboFlags_HeightLargest))
    return false;
  SearchRows rows;
  fill(rows);
  const bool picked = DrawPopup(rows, current, pick, manual, favorites);
  ImGui::EndCombo();
  return picked;
}

int TypedDef(const std::string &text) {
  int id = 0;
  if (EntryId(text, id))
    return HasDefIndex(id) ? id : -1;
  return DefIndex(text.c_str());
}

std::string ListName(const std::map<std::string, Translation> &dir, const std::string &name) {
  const std::string *translated = TranslationOf(dir, name);
  return translated ? *translated : name;
}
