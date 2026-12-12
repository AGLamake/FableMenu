#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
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

// how the village feels about the hero now
void Head(const std::string &) {
  CTCVillage *village = Village();
  if (!village) {
    Warning(GetLang().ReadString("Village", "village_no_village", "No Village"));
    return;
  }
  const std::vector<std::string> names = Attitudes();
  const int stance = village->GetStanceToHero();
  if (stance >= 0 && stance < (int)names.size())
    ImGui::Text("%s: %s", GetLang().ReadString("Village", "village_attitude_now", "Attitude now").c_str(),
                names[stance].c_str());
  if (village->IsHeroWanted())
    Warning(GetLang().ReadString("Village", "village_hero_wanted", "The hero is wanted here"));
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

void EnableVillager(bool enable) {
  const std::string def = villager;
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

      Picker("vdef", FnInGame,
             [] {
               static SearchList villagers;
               SearchPick pick;
               if (SearchCombo("##vdef", ListName(crt_dir, villager),
                               villagers.Get([](SearchRows &rows) { AddSearchRows(rows, crt_dir); }), -1, pick, true))
                 villager = pick.value;
             }),
      When(VillagerChosen, FnButton("vdis", FnInGame, [] { EnableVillager(false); })),
      When(VillagerChosen, FnButton("ven", FnInGame, [] { EnableVillager(true); })),
      When(HasVillage, FnButton("vrepop", flags | FnConfirm, Repopulate)),
      When(HasVillage, FnButton("vlimbo", flags | FnConfirm, [] {
             OnVillage([](CTCVillage *village, CWorld *) { village->SetVillageLimbo(1); });
           })),
  });
}
