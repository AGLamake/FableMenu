#include "HeroSnapshot.h"

#include "HeroProgress.h"
#include "SnapshotRule.h"
#include "menu/MenuCommon.h"
#include "menu/WorldParts.h"
#include "../gui/log.h"
#include <atomic>
#include <cmath>
#include <mutex>

namespace HeroSnapshot {
namespace {

enum class Action { None, Take, Restore };

struct Values {
  ThingTransform::State place;
  float health = 0, maxHealth = 0;
  float time = 0;
  int weather[3] = {};

  bool hasStats = false;
  int will = 0, maxWill = 0, gold = 0, morality = 0;
  float age = 0, fatness = 0, sunTan = 0;

  bool hasExperience = false;
  int generalExperience = 0;
  int experience[TOTAL_EXPERIENCE] = {};

  // strength, berserk, will, skill, age, alignment, fatness
  bool hasMorph = false;
  float morph[7] = {};
  bool kid = false;
};

std::atomic<int> pending{0};
std::atomic<int> result{static_cast<int>(Result::None)};
std::atomic<bool> moving{false};
std::mutex infoMutex;
Info info;

// the game thread's own
Values point;
bool taken = false;
SnapshotRule::Arrival arrival;

float *MorphValue(CTCHeroMorph *morph, int index) {
  float *values[] = {&morph->m_fStrength, &morph->m_fBerserk, &morph->m_fWill, &morph->m_fSkill,
                     &morph->m_fAge,      &morph->m_fAlign,   &morph->m_fFat};
  return values[index];
}

bool CanTeleport() {
  static const bool matches = Memory::MemEquals(0x89B780, {0x83, 0xec, 0x40, 0xa1, 0xa8, 0xc8, 0x39, 0x01});
  return matches;
}

// a result other than None if nothing can be done now
Result Blocked(CWorld *wrld, CThing *hero) {
  if (!wrld || wrld->isLoadRegion() || wrld->isLoadSave() || !hero || !hero->isThingAlive() ||
      !(hero->m_fHealth > 0.0f) || !wrld->GetDayTime())
    return Result::Unavailable;
  CGameScriptInterface *script = wrld->GetScriptInterface();
  if (!script)
    return Result::Unavailable;
  if (script->IsInCutscene() || script->IsCameraInScriptedMode())
    return Result::Cutscene;
  return Result::None;
}

bool Read(CWorld *wrld, CThing *hero, Values &values) {
  if (!ThingTransform::Read(hero, values.place) || !ThingTransform::Valid(values.place))
    return false;
  values.health = hero->m_fHealth;
  values.maxHealth = hero->m_fMaxHealth;
  values.time = *wrld->GetDayTime();
  for (int i = 0; i < 3; ++i)
    values.weather[i] = WeatherChosen(i);

  if (auto *stats = (CTCHeroStats *)hero->GetTC(TCI_HERO_STATS)) {
    values.hasStats = true;
    values.will = stats->m_nStamina;
    values.maxWill = stats->m_nMaxStamina;
    values.gold = stats->m_nMoney;
    values.morality = stats->m_nMorality;
    values.age = stats->m_fAge;
    values.fatness = stats->m_fFatness;
    values.sunTan = stats->m_fSunTan;
  }
  auto *experience = (CTCHeroExperience *)hero->GetTC(TCI_HERO_EXPERIENCE);
  if (experience && experience->m_pExperience) {
    values.hasExperience = true;
    values.generalExperience = experience->m_nGeneralExperience;
    for (int i = 0; i < TOTAL_EXPERIENCE; ++i)
      values.experience[i] = experience->m_pExperience[i];
  }
  if (auto *morph = (CTCHeroMorph *)hero->GetTC(TCI_APPEARANCE_MORPH)) {
    values.hasMorph = true;
    for (int i = 0; i < 7; ++i)
      values.morph[i] = *MorphValue(morph, i);
    values.kid = morph->m_bKid;
  }
  return true;
}

void Take(CWorld *wrld, CThing *hero) {
  Values values;
  if (!Read(wrld, hero, values)) {
    result.store(static_cast<int>(Result::Unavailable));
    return;
  }
  point = values;
  taken = true;
  {
    std::lock_guard<std::mutex> lock(infoMutex);
    info = {true, values.time, static_cast<int>(values.health), values.gold};
  }
  result.store(static_cast<int>(Result::Taken));
  const CVector &at = values.place.position;
  LogInfo("Return point taken at %.1f %.1f %.1f, health %.0f, gold %d", at.X, at.Y, at.Z, values.health,
          values.gold);
}

void RestoreValues(CWorld *wrld, CThing *hero) {
  CGameScriptInterface *script = wrld->GetScriptInterface();
  auto *stats = (CTCHeroStats *)hero->GetTC(TCI_HERO_STATS);
  auto *morph = (CTCHeroMorph *)hero->GetTC(TCI_APPEARANCE_MORPH);

  // The game's own changes first: they move the looks too, the values written
  // after them have the last word
  if (point.hasStats && stats) {
    if (stats->m_nMorality != point.morality)
      HeroProgress::ApplyMorality(hero, script, point.morality);
    if (point.hasMorph && morph && morph->m_bKid != point.kid)
      HeroProgress::ApplyTeenager(hero, script, point.kid);
    if (std::fabs(stats->m_fAge - point.age) >= 0.5f)
      HeroProgress::ApplyAge(hero, script, point.age);

    stats->m_nMorality = point.morality;
    stats->m_fAge = point.age;
    stats->m_fFatness = point.fatness;
    stats->m_fSunTan = point.sunTan;
    stats->m_nMaxStamina = point.maxWill;
    stats->m_nStamina = point.will;
    stats->m_nMoney = point.gold;
  }

  auto *experience = (CTCHeroExperience *)hero->GetTC(TCI_HERO_EXPERIENCE);
  if (point.hasExperience && experience && experience->m_pExperience) {
    experience->m_nGeneralExperience = point.generalExperience;
    for (int i = 0; i < TOTAL_EXPERIENCE; ++i)
      experience->m_pExperience[i] = point.experience[i];
  }

  if (point.hasMorph && morph) {
    for (int i = 0; i < 7; ++i)
      *MorphValue(morph, i) = point.morph[i];
    morph->m_bKid = point.kid;
    morph->m_bUpdate = true;
  }

  hero->m_fMaxHealth = point.maxHealth;
  hero->m_fHealth = point.health;

  *wrld->GetDayTime() = point.time;
  for (int i = 0; i < 3; ++i)
    ChooseWeather(i, point.weather[i]);
}

// the game's own move: it loads the other region when the point is there
bool SendHero(CWorld *wrld, CThing *hero) {
  if (!CanTeleport() || !ThingTransform::OnAnyMap(point.place.position))
    return false;
  CBulletTimeManager *bulletTime = wrld->GetBulletTime();
  if (FableMenu::ms_bSlowmotion && bulletTime)
    bulletTime->m_bActive = 0;
  wrld->GetScriptInterface()->EntityTeleportToPosition(hero, &point.place.position, 0.0f);
  return true;
}

void Restore(CWorld *wrld, CThing *hero) {
  RestoreValues(wrld, hero);
  if (!SendHero(wrld, hero)) {
    result.store(static_cast<int>(Result::NotMoved));
    LogWarning("Return point: the hero was not moved");
    return;
  }
  arrival.Start();
  result.store(static_cast<int>(Result::Moving));
}

void FollowHero(CWorld *wrld, CThing *hero) {
  const bool loading = wrld->isLoadRegion() || !hero;
  const CVector *at = loading ? nullptr : hero->GetPosition();
  float distance = SnapshotRule::closeEnough * 100.0f;
  if (at) {
    const float x = at->X - point.place.position.X, y = at->Y - point.place.position.Y;
    distance = std::sqrt(x * x + y * y);
  }

  switch (arrival.Update(loading, distance)) {
  case SnapshotRule::Step::Arrived: {
    // only the way the hero looks, he already stands where the game put him
    ThingTransform::State state = point.place;
    state.position = *at;
    ThingTransform::Write(hero, state);
    result.store(static_cast<int>(Result::Restored));
    LogInfo("Return point restored, health %.0f", hero->m_fHealth);
    break;
  }
  case SnapshotRule::Step::GiveUp:
    result.store(static_cast<int>(Result::NotMoved));
    LogWarning("Return point: the hero did not get there");
    break;
  default:
    break;
  }
}

} // namespace

void RequestTake() {
  int expected = 0;
  pending.compare_exchange_strong(expected, static_cast<int>(Action::Take));
}

void RequestRestore() {
  int expected = 0;
  pending.compare_exchange_strong(expected, static_cast<int>(Action::Restore));
}

bool Busy() { return pending.load() != 0 || moving.load(); }

Info Point() {
  std::lock_guard<std::mutex> lock(infoMutex);
  return info;
}

Result LastResult() { return static_cast<Result>(result.load()); }

void Update(CWorld *wrld) {
  if (!wrld || wrld->isLoadSave()) {
    // the way there belongs to the world that goes away, the point stays
    arrival.Cancel();
    moving.store(false);
    pending.store(0);
    result.store(static_cast<int>(Result::None));
    return;
  }

  CThing *hero = Game::Hero();
  if (arrival.Active())
    FollowHero(wrld, hero);

  const Action action = static_cast<Action>(pending.load());
  if (action != Action::None && !arrival.Active()) {
    const Result blocked = Blocked(wrld, hero);
    if (blocked != Result::None)
      result.store(static_cast<int>(blocked));
    else if (action == Action::Take)
      Take(wrld, hero);
    else if (taken)
      Restore(wrld, hero);
    pending.store(0);
  }
  moving.store(arrival.Active());
}

} // namespace HeroSnapshot
