#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include <algorithm>
#include <map>
#include "../Theme.h"
#include "../../menu/DefNames.h"
#include "../../menu/SearchList.h"
#include "../../menu/VillageParts.h"

// The nearest village: how it treats the hero, its guards and villagers

namespace {

const unsigned flags = FnInGame | FnPinnable;

std::string villager;
bool guards = true;

CTCVillage *Village() {
  CPlayer *player = Game::MainPlayer();
  return player ? player->GetPNearestTCVillage() : nullptr;
}

bool HasVillage() { return Village() != nullptr; }

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

void Warning(const std::string &text) { ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f), "%s", text.c_str()); }

std::vector<std::string> Attitudes() {
  return {GetLang().ReadString("Village", "village_attitude_neutral", "Neutral"),
          GetLang().ReadString("Village", "village_attitude_hostile", "Hostile"),
          GetLang().ReadString("Village", "village_attitude_friendly", "Friendly")};
}

int Stance() {
  CTCVillage *village = Village();
  return village ? village->GetStanceToHero() : 0;
}

// the name of the region around the village, empty for one without a name
std::string VillageName() {
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  const CCharString *region = script ? script->GetRegionName() : nullptr;
  if (!region || !region->unk)
    return std::string();
  const char *name = const_cast<CCharString *>(region)->GetStringData();
  return name ? NewMenuText("NewMenu", std::string("region_") + name) : std::string();
}

// the name of the village, how it feels about the hero and whether he is wanted,
// on one line where it fits
void Head(const std::string &) {
  CTCVillage *village = Village();
  if (!village) {
    Warning(GetLang().ReadString("Village", "village_no_village", "No Village"));
    return;
  }
  const float gap = ImGui::GetFontSize() * 1.1f;
  const auto next = [gap](float width) {
    const float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
    if (ImGui::GetItemRectMax().x + gap + width <= right)
      ImGui::SameLine(0.0f, gap);
  };
  const std::string title = VillageName();
  // the small text stands on the line of the name
  float down = 0.0f;
  if (!title.empty()) {
    down = (std::max)(0.0f, TitleFont()->FontSize - ImGui::GetFontSize() - 3.0f);
    ImGui::PushFont(TitleFont());
    ImGui::TextUnformatted(title.c_str());
    ImGui::PopFont();
  }

  const std::vector<std::string> names = Attitudes();
  const int stance = village->GetStanceToHero();
  if (stance >= 0 && stance < (int)names.size()) {
    // neutral, hostile, friendly
    const ImVec4 colors[] = {ThemeColor::text, ThemeColor::dangerText, {0.486f, 0.769f, 0.498f, 1.0f}};
    const std::string now = GetLang().ReadString("Village", "village_attitude_now", "Attitude now") + ":";
    const std::string name = ToLowerUTF8(names[stance].c_str());
    const float top = ImGui::GetCursorPosY();
    if (!title.empty())
      next(ImGui::CalcTextSize((now + " " + name).c_str()).x);
    const bool beside = ImGui::GetCursorPosY() != top;
    const float line = ImGui::GetCursorPosY() + (beside ? down : 0.0f);
    ImGui::SetCursorPosY(line);
    ImGui::TextDisabled("%s", now.c_str());
    ImGui::SameLine();
    ImGui::SetCursorPosY(line);
    ImGui::TextColored(colors[stance], "%s", name.c_str());
  }

  const bool wanted = village->IsHeroWanted();
  const std::string state = wanted ? GetLang().ReadString("Village", "village_hero_wanted", "The hero is wanted here")
                                   : NewMenuText("NewMenu", "vil_not_wanted");
  next(ImGui::CalcTextSize(state.c_str()).x);
  if (wanted)
    ImGui::TextColored(ThemeColor::dangerText, "%s", state.c_str());
  else
    ImGui::TextDisabled("%s", state.c_str());
}

void Attitude(const std::string &) {
  DrawFunction("vatt");
  DrawFunction("vcrimes");
}

// runs on the nearest village from the next world update
template <typename Change> void OnVillage(Change change) {
  WorldActions::Queue([change](CWorld *wrld) {
    if (CTCVillage *village = NearestVillage())
      change(village, wrld);
  });
}

void SetAttitude(int attitude) {
  OnVillage([attitude](CTCVillage *village, CWorld *wrld) {
    CThing *thing = ((CTCBase *)village)->m_pParentThing;
    if (thing && wrld->GetScriptInterface())
      wrld->GetScriptInterface()->SetVillageAttitude(thing, (EScriptVillageAttitude)attitude);
  });
}

void Repopulate() {
  OnVillage([](CTCVillage *village, CWorld *wrld) {
    CThing *thing = ((CTCBase *)village)->m_pParentThing;
    if (thing && wrld->GetScriptInterface())
      wrld->GetScriptInterface()->RepopulateVillage(thing);
  });
}

void EnableVillager(const std::string &def, bool enable) {
  OnVillage([def, enable](CTCVillage *village, CWorld *) {
    CCharString name(const_cast<char *>(def.c_str()));
    village->EnableVillagerDefTypes(enable, &name);
  });
}

bool VillagerChosen() { return HasVillage() && !villager.empty(); }

bool Respawns(CGuardRespawns &respawns) {
  CTCVillage *village = Village();
  return village && village->GetGuardRespawns(&respawns);
}

bool HasLevels() {
  CGuardRespawns respawns;
  return Respawns(respawns) && respawns.tiers > 1;
}

float Level() {
  CTCVillage *village = Village();
  CGuardRespawns respawns;
  if (!Respawns(respawns))
    return 1.0f;
  return 1.0f + GuardTierFromCount(respawns.quantities, respawns.tiers, village->GetGuardRespawnCount());
}

void SetLevel(float level) {
  CGuardRespawns respawns;
  if (!Respawns(respawns))
    return;
  const int count = GuardCountForTier(respawns.quantities, respawns.tiers, (int)level - 1);
  OnVillage([count](CTCVillage *village, CWorld *) { village->SetGuardRespawnCount(count); });
}

// how many guards came and who comes next
void Guards(const std::string &) {
  CTCVillage *village = Village();
  if (!village)
    return;
  CGuardRespawns respawns;
  if (!village->GetGuardRespawns(&respawns)) {
    Note(GetLang().ReadString("Village", "village_guard_none", "No guard reinforcements"));
    return;
  }
  Note(GetLang().ReadString("Village", "village_guard_respawn_help",
      "Killed guards come back as the next guard type of the list once the village has spawned as many as the earlier types allow. These numbers belong to the village and are saved with the game."));
  ImGui::Text("%s: %d", GetLang().ReadString("Village", "village_guard_spawned", "Guards spawned").c_str(),
              village->GetGuardRespawnCount());
  DrawGuardTiers(respawns);
}

} // namespace

namespace {

// the name of a definition in the game and as the menu shows it
const DefName &VillagerName(int def) {
  static std::map<int, DefName> names;
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    generation = dictionaryGeneration;
    names.clear();
  }
  const auto found = names.find(def);
  if (found != names.end())
    return found->second;
  DefName entry;
  if (CGameDefinitionManager *manager = CGameDefinitionManager::GetDefinitionManager()) {
    CDefString defName;
    manager->GetDefNameFromGlobalIndex(&defName, def);
    CCharString buffer;
    CDefString::GetString(&buffer, defName.tablePos);
    const char *internal = buffer.unk ? buffer.GetStringData() : nullptr;
    entry.internal = internal ? internal : "";
    const std::string *translated = TranslationOf(crt_dir, entry.internal);
    entry.display = translated ? *translated : entry.internal;
  }
  return names.emplace(def, std::move(entry)).first->second;
}

} // namespace

void ListResidents(CTCVillage *village, std::vector<Resident> &residents) {
  static std::vector<CVillagerPlace> places;
  village->GetVillagerPlaces(places);
  residents.clear();
  for (const CVillagerPlace &place : places) {
    if (place.def <= 0)
      continue;
    auto found = std::find_if(residents.begin(), residents.end(),
                              [&place](const Resident &r) { return r.def == place.def; });
    if (found == residents.end()) {
      const DefName &name = VillagerName(place.def);
      if (name.internal.empty())
        continue;
      found = residents.insert(residents.end(), {place.def, name.internal, name.display, 0, false});
    }
    found->here += place.villager && !IsDeadOrBody(place.villager);
    found->on = found->on || place.enabled;
  }
}

namespace {

// every kind of villager of the village, to let it appear or not
void Residents(const std::string &) {
  CTCVillage *village = Village();
  if (!village) {
    Warning(GetLang().ReadString("Village", "village_no_village", "No Village"));
    return;
  }
  std::vector<Resident> residents;
  ListResidents(village, residents);
  if (residents.empty()) {
    Note(NewMenuText("NewMenu", "vil_no_residents"));
    return;
  }
  std::sort(residents.begin(), residents.end(),
            [](const Resident &a, const Resident &b) { return a.name < b.name; });

  Note(NewMenuText("NewMenu", "vil_residents_note"));
  const std::string &here = NewMenuText("NewMenu", "vil_here");
  for (const Resident &resident : residents) {
    ImGui::PushID(resident.def);
    bool on = resident.on;
    if (SwitchRow(resident.name, here + " " + std::to_string(resident.here), &on))
      EnableVillager(resident.internal, on);
    NewMenu::SetHintOnHover(resident.name, NewMenuText("NewMenu", "vil_resident_hint"));
    ImGui::PopID();
  }
}

// as many levels as the village has
MenuFunction Levels() {
  MenuFunction fn = FnSlider("vglvl", FnInGame, 1.0f, 8.0f, 1.0f, Level, SetLevel);
  fn.range = [](float &min, float &max) {
    CGuardRespawns respawns;
    min = 1.0f;
    max = Respawns(respawns) ? (float)respawns.tiers : 1.0f;
  };
  return fn;
}

} // namespace

void RegisterVillageSection() {
  RegisterFunctions({
      FnBlock("~vilhead", FnInGame, Head),
      FnBlock("~vatt", FnInGame, Attitude),
      When(HasVillage, FnChoice("vatt", flags | FnConfirm, Attitudes, Stance, SetAttitude)),
      When(HasVillage, FnButton("vcrimes", flags, [] {
             OnVillage([](CTCVillage *village, CWorld *) { village->ClearCrimes(); });
           })),
      When(HasVillage, FnToggle("vguards", flags, [] { return guards; },
                                [](bool on) {
                                  guards = on;
                                  OnVillage([on](CTCVillage *village, CWorld *) { village->EnableGuards(on); });
                                })),
      When(HasLevels, Levels()),
      FnToggle("vgstop", flags, [] { return stopLastGuardTier.load(); },
               [](bool on) {
                 ApplyToggle(RT_STOP_LAST_GUARD_TIER, on, nullptr);
                 RememberToggle(RT_STOP_LAST_GUARD_TIER, stopLastGuardTier.load());
               }),
      FnBlock("~guards", FnInGame, Guards),
      FnBlock("~residents", FnInGame, Residents),

      Picker("vdef", FnInGame,
             [] {
               static SearchList villagers;
               SearchPick pick;
               if (SearchCombo("##vdef", ListName(crt_dir, villager),
                               villagers.Get([](SearchRows &rows) { AddSearchRows(rows, crt_dir); }), -1, pick, true, 0, "creatures"))
                 villager = pick.value;
             }),
      When(VillagerChosen, FnButton("vdis", FnInGame, [] { EnableVillager(villager, false); })),
      When(VillagerChosen, FnButton("ven", FnInGame, [] { EnableVillager(villager, true); })),
      When(HasVillage, FnButton("vrepop", flags | FnConfirm, Repopulate)),
      When(HasVillage, FnButton("vlimbo", flags | FnConfirm, [] {
             OnVillage([](CTCVillage *village, CWorld *) { village->SetVillageLimbo(1); });
           })),
  });
}
