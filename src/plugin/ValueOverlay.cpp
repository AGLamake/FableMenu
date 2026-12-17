#include "ValueOverlay.h"

#include "OverlayRule.h"
#include "menu/MenuCommon.h"
#include "script/LuaThing.h"
#include "ui/Strings.h"
#include "ui/Theme.h"
#include <mutex>

namespace ValueOverlay {
namespace {

// world updates between two reads
constexpr int interval = 6;
// older than this the values are of a game that no longer runs: a pause, a
// load or the front end
constexpr DWORD staleAfter = 500;

std::mutex valuesMutex;
OverlayRule::Values current;
DWORD readAt = 0;

OverlayRule::Values Read(CWorld *wrld, int items) {
  OverlayRule::Values values;
  CThing *hero = Game::Hero();
  if (!hero)
    return values;

  if (const CVector *position = hero->GetPosition()) {
    values.hero = true;
    values.x = position->X;
    values.y = position->Y;
    values.z = position->Z;
    values.health = static_cast<int>(hero->m_fHealth);
    values.maxHealth = static_cast<int>(hero->m_fMaxHealth);
  }
  if (auto *stats = (CTCHeroStats *)hero->GetTC(TCI_HERO_STATS)) {
    values.stats = true;
    values.will = stats->m_nStamina;
    values.maxWill = stats->m_nMaxStamina;
  }
  if (const float *time = wrld->GetDayTime()) {
    values.clock = true;
    values.time = *time;
  }
  if (items & (1 << OverlayRule::Region))
    values.region = LuaThing::RegionName();
  if (items & (1 << OverlayRule::Village)) {
    if (CTCVillage *village = NearestVillage())
      values.village = village->GetStanceToHero();
  }
  return values;
}

OverlayRule::Labels ReadLabels() {
  OverlayRule::Labels labels;
  const char *ids[OverlayRule::Count] = {"ovpos", "ovhp", "ovwill", "ovtime", "ovregion", "ovvillage"};
  for (int i = 0; i < OverlayRule::Count; ++i)
    labels.name[i] = NewMenuText("Functions", ids[i]);
  labels.attitude[0] = GetLang().ReadString("Village", "village_attitude_neutral", "Neutral");
  labels.attitude[1] = GetLang().ReadString("Village", "village_attitude_hostile", "Hostile");
  labels.attitude[2] = GetLang().ReadString("Village", "village_attitude_friendly", "Friendly");
  return labels;
}

} // namespace

void Update(CWorld *wrld) {
  static int frame = 0;
  const int items = SettingsMgr->iOverlayItems;
  if (!items || !wrld || wrld->isLoadRegion() || wrld->isLoadSave()) {
    frame = 0;
    return;
  }
  if (frame++ % interval)
    return;

  const OverlayRule::Values values = Read(wrld, items);
  std::lock_guard<std::mutex> lock(valuesMutex);
  current = values;
  readAt = GetTickCount();
}

void Draw() {
  const int items = SettingsMgr->iOverlayItems;
  if (!items)
    return;
  OverlayRule::Values values;
  {
    std::lock_guard<std::mutex> lock(valuesMutex);
    if (GetTickCount() - readAt > staleAfter)
      return;
    values = current;
  }
  const std::vector<std::string> lines = OverlayRule::Lines(items, values, ReadLabels());
  if (lines.empty())
    return;

  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const OverlayRule::Place place = OverlayRule::Corner(SettingsMgr->iOverlayCorner, screen.x, screen.y, 16.0f);
  ImGui::SetNextWindowPos({place.x, place.y}, ImGuiCond_Always, {place.pivotX, place.pivotY});
  ImGui::SetNextWindowBgAlpha(0.7f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
  ImGui::PushStyleColor(ImGuiCol_Border, AccentColor());
  if (ImGui::Begin("##values", nullptr,
                   ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove |
                       ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
                       ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize)) {
    for (const std::string &line : lines)
      ImGui::TextUnformatted(line.c_str());
  }
  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar();
}

} // namespace ValueOverlay
