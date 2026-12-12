#include "Sections.h"
#include "HeroCommon.h"
#include "../../FishWeight.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../../CodePatches.h"
#include "../../HeroProgress.h"
#include "../../menu/HeroParts.h"
#include "../../menu/SearchList.h"

// State and progress of the hero

namespace {

const unsigned flags = FnInGame | FnPinnable;

int renownToGive = 1000;
float adrenaline = 1.0f;

void Vitals(const std::string &) {
  DrawFunction("hp");
  DrawFunction("maxhp");
  DrawFunction("mp");
  DrawFunction("maxmp");
}

void AddGold(int amount) {
  if (CTCHeroStats *stats = Stats())
    stats->m_nMoney = InputLimits::Clamp(stats->m_nMoney + amount, 0, InputLimits::maxGold);
}

void Gold(const std::string &) {
  DrawFunction("gold");
  ImGui::BeginDisabled(!Stats());
  if (ImGui::Button("+1000"))
    AddGold(1000);
  ImGui::SameLine();
  if (ImGui::Button("+10000"))
    AddGold(10000);
  ImGui::EndDisabled();
}

void Orbs(const std::string &) {
  DrawFunction("xpg");
  DrawFunction("xps");
  DrawFunction("xpw");
  DrawFunction("xpk");
}

void Moral(const std::string &) { DrawFunction("moral"); }

// A whole number kept by the game in one of the hero's components
MenuFunction Count(const char *id, int max, float step, std::function<int *()> at) {
  MenuFunction fn = FnNumber(id, flags, 0.0f, (float)max, step, [at] { return (float)*at(); },
                             [at, max](float value) {
                               if (int *number = at())
                                 *number = InputLimits::Clamp((int)value, 0, max);
                             });
  fn.ready = [at] { return at() != nullptr; };
  return fn;
}

MenuFunction Stat(const char *id, float step, float CTCHeroStats::*member) {
  return When(Has(TCI_HERO_STATS),
              FnNumber(id, flags, -100000.0f, 100000.0f, step, [member] { return Stats()->*member; },
                       [member](float value) {
                         if (CTCHeroStats *stats = Stats())
                           stats->*member = value;
                       }));
}

MenuFunction Mark(const char *id, bool CTCHeroStats::*member) {
  return When(Has(TCI_HERO_STATS), FnToggle(id, flags, [member] { return Stats()->*member; },
                                            [member](bool on) {
                                              if (CTCHeroStats *stats = Stats())
                                                stats->*member = on;
                                            }));
}

int *Experience(int kind) {
  CTCHeroExperience *exp = HeroTC<CTCHeroExperience>(TCI_HERO_EXPERIENCE);
  if (!exp)
    return nullptr;
  return kind < 0 ? &exp->m_nGeneralExperience : &exp->m_pExperience[kind];
}

int *FishingLevel() {
  CTCHeroExperience *exp = HeroTC<CTCHeroExperience>(TCI_HERO_EXPERIENCE);
  return exp ? &exp->m_nFishingLevel : nullptr;
}

float *MoveSpeed(int type) {
  CThing *hero = Game::Hero();
  return hero ? (float *)((int)hero + 0x18C + type * sizeof(int)) : nullptr;
}

MenuFunction Speed(const char *id, int type) {
  return When(Has(TCI_HASTE), FnNumber(id, flags, 0.0f, 100.0f, 0.1f, [type] { return *MoveSpeed(type); },
                                       [type](float value) {
                                         if (float *speed = MoveSpeed(type))
                                           *speed = value;
                                       }));
}

MenuFunction Flag(const char *id, bool CTCHero::*member) {
  return When(Has(TCI_HERO),
              FnToggle(id, flags, [member] { return HeroTC<CTCHero>(TCI_HERO)->*member; },
                       [member](bool on) {
                         if (CTCHero *hero = HeroTC<CTCHero>(TCI_HERO))
                           hero->*member = on;
                       }));
}

CTCPhysicsStandard *Physics() { return HeroTC<CTCPhysicsStandard>(TCI_PHYSICS); }

ThingTransform::State Placement(bool &writable) {
  CThing *hero = Game::Hero();
  ThingTransform::State state{};
  writable = hero && ThingTransform::CanWrite(hero) && ThingTransform::Read(hero, state);
  if (!writable && Physics()) {
    state.position = *Physics()->GetPosition();
    state.orientation = *Physics()->GetRHSet();
  }
  return state;
}

// Position and orientation go through the game's reset calls from the next
// world update, a plain write would leave the hero sliding from his old place
MenuFunction Placed(const char *id, bool turns, std::function<CVector &(ThingTransform::State &)> part) {
  MenuFunction fn = FnVector(id, flags,
                             [part](float *out) {
                               bool writable;
                               ThingTransform::State state = Placement(writable);
                               const CVector &value = part(state);
                               out[0] = value.X;
                               out[1] = value.Y;
                               out[2] = value.Z;
                             },
                             [part](const float *typed) {
                               bool writable;
                               ThingTransform::State state = Placement(writable);
                               if (!writable)
                                 return;
                               CVector &value = part(state);
                               value.X = typed[0];
                               value.Y = typed[1];
                               value.Z = typed[2];
                               WorldActions::QueueOnThing(Game::Hero(), [state](CWorld *, CThing *thing) {
                                 if (!(reinterpret_cast<unsigned char *>(thing)[0x91] & 1))
                                   ThingTransform::Write(thing, state);
                               });
                             });
  fn.ready = [turns] {
    CThing *hero = Game::Hero();
    return hero && Physics() && ThingTransform::CanWrite(hero) && (!turns || ThingTransform::CanRotate(hero));
  };
  return fn;
}

void SetMorality(float value) {
  CTCHeroStats *stats = Stats();
  if (!stats)
    return;
  if (HeroProgress::MoralityMax() > 0)
    HeroProgress::RequestMorality((int)value);
  else
    stats->m_nMorality = (int)value;
}

MenuFunction Morality() {
  MenuFunction fn = FnSlider("moral", flags | FnOnRelease, -1000.0f, 1000.0f, 1.0f,
                             [] { return (float)Stats()->m_nMorality; }, SetMorality);
  fn.range = [](float &min, float &max) {
    const int limit = HeroProgress::MoralityMax();
    if (limit > 0) {
      min = (float)-limit;
      max = (float)limit;
    }
  };
  // a quest can lock it
  fn.ready = [] { return Stats() && (HeroProgress::MoralityMax() <= 0 || Stats()->m_bMoralityChangeEnabled); };
  return fn;
}

MenuFunction RenownLevel() {
  MenuFunction fn = FnSlider("renlvl", flags | FnOnRelease, 1.0f, 10.0f, 1.0f,
                             [] { return (float)Stats()->m_nRenownLevel; },
                             [](float value) {
                               CTCHeroStats *stats = Stats();
                               if (!stats)
                                 return;
                               if (HeroProgress::Available())
                                 HeroProgress::RequestRenownLevel((int)value);
                               else {
                                 stats->m_nRenownLevel = (int)value;
                                 stats->CheckForNewExpressions();
                               }
                             });
  fn.range = [](float &, float &max) { max = (float)Stats()->m_nRenownMaxLevel; };
  fn.ready = Has(TCI_HERO_STATS);
  return fn;
}

void GiveRenown() {
  const std::string &name = NewMenuText("Functions", "rengive");
  CTCHeroStats *stats = Stats();
  ImGui::BeginDisabled(!stats || !HeroProgress::Available() || HeroProgress::Busy());
  if (ImGui::Button(name.c_str()))
    HeroProgress::RequestRenown(renownToGive);
  ImGui::EndDisabled();
  if (!stats)
    return;
  ImGui::SameLine();
  ImGui::TextDisabled(GetLang().ReadString("Data", "data_renown_total", "Renown: %d").c_str(), stats->m_nRenownTotal);
}

// The title of the hero, its definition is at +0x14 of CTCHero
int HeroTitle() {
  static const bool known = Memory::MemEquals(0x6CA43F, {0x89, 0x56, 0x10, 0x89, 0x5E, 0x14});
  CTCHero *hero = HeroTC<CTCHero>(TCI_HERO);
  return known && hero ? *reinterpret_cast<const int *>(reinterpret_cast<const char *>(hero) + 0x14) : 0;
}

void Title() {
  static int shownTitle = 0;
  static int titleObject = 0;
  const char *prefix = "OBJECT_HERO_TITLE";
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  const int current = HeroTitle();
  // the name of the hero's own title, looked up when it changes
  if (current > 0 && current != shownTitle && defs) {
    shownTitle = current;
    for (const auto &pair : object_dir) {
      if (pair.second.original.find(prefix) != 0)
        continue;
      CCharString name((char *)pair.second.original.c_str());
      if (defs->GetDefGlobalIndexFromName(&name) == current) {
        EntryId(pair.first, titleObject);
        break;
      }
    }
  }
  const auto found = object_dir.find(std::to_string(titleObject));
  CThing *hero = Game::Hero();
  ImGui::BeginDisabled(!hero || !HeroTC<CTCHero>(TCI_HERO));
  SearchPick pick;
  if (SearchCombo("##v", found == object_dir.end() ? "" : found->second.translate, [prefix](SearchRows &rows) {
        for (const auto &pair : object_dir) {
          int id = 0;
          if (pair.second.original.find(prefix) == 0 && EntryId(pair.first, id))
            AddSearchRow(rows, id, pair.second.translate);
        }
      }, titleObject, pick)) {
    const auto chosen = object_dir.find(std::to_string(pick.id));
    const int def = chosen == object_dir.end() ? 0 : DefIndex(chosen->second.original.c_str());
    if (def > 0) {
      titleObject = pick.id;
      QueueOnTC<CTCHero>(hero, TCI_HERO, [def](CTCHero *hero) { hero->SetTitle(def); });
    }
  }
  ImGui::EndDisabled();
}

MenuFunction Age() {
  MenuFunction fn = FnSlider("age", flags | FnOnRelease, 0.0f, 200.0f, 1.0f, [] { return Stats()->m_fAge; },
                             [](float age) {
                               CTCHeroStats *stats = Stats();
                               if (!stats)
                                 return;
                               float min = 0.0f, max = 0.0f;
                               if (HeroProgress::AgeRange(min, max))
                                 HeroProgress::RequestAge(age);
                               else
                                 stats->m_fAge = age;
                             });
  fn.range = [](float &min, float &max) {
    float from = 0.0f, to = 0.0f;
    if (HeroProgress::AgeRange(from, to)) {
      min = from;
      max = to;
    }
  };
  fn.ready = Has(TCI_HERO_STATS);
  return fn;
}

void LearnAll() {
  WorldActions::Queue([](CWorld *) {
    CThing *hero = Game::Hero();
    for (int i = 1; hero && i < MAX_NUMBER_OF_HERO_ABILITIES; i++)
      hero->LearnAbility((EHeroAbility)i, 1, -1, 1);
  });
}

bool SlowmotionOn() {
  CWorld *world = Game::World();
  CBulletTimeManager *time = world ? world->GetBulletTime() : nullptr;
  return time && time->m_bActive;
}

const int movementTypes[] = {DEFAULT_MOVEMENT, WALK_MOVEMENT, JOG_MOVEMENT, RUN_MOVEMENT};

} // namespace

void RegisterHeroSection() {
  const unsigned cheats = FnInGame | FnHotkey | FnPinnable;
  RegisterFunctions({
      FnBlock("~vitals", 0, Vitals),
      FnToggle("inf_hp", cheats, [] { return GetMenu().m_bGodMode; },
               [](bool on) {
                 GetMenu().m_bGodMode = on;
                 RememberToggle(RT_INFINITE_HEALTH, on);
               }),
      FnToggle("inf_will", cheats, [] { return GetMenu().m_bInfiniteWill; },
               [](bool on) {
                 GetMenu().m_bInfiniteWill = on;
                 RememberToggle(RT_INFINITE_WILL, on);
               }),
      FnToggle("god", cheats, [] { return NGlobalConsole::HeroGodMode; },
               [](bool on) {
                 NGlobalConsole::HeroGodMode = on;
                 RememberToggle(RT_HERO_GOD_MODE, on);
               }),
      When([] { return Game::Hero() != nullptr; },
           FnNumber("hp", flags, 1.0f, InputLimits::maxHealth, 10.0f, [] { return Game::Hero()->m_fHealth; },
                    [](float value) {
                      if (CThing *hero = Game::Hero())
                        hero->m_fHealth = value;
                    })),
      When([] { return Game::Hero() != nullptr; },
           FnNumber("maxhp", flags, 1.0f, InputLimits::maxHealth, 10.0f, [] { return Game::Hero()->m_fMaxHealth; },
                    [](float value) {
                      if (CThing *hero = Game::Hero())
                        hero->m_fMaxHealth = value;
                    })),
      Count("mp", InputLimits::maxWill, 10.0f, [] { return Stats() ? &Stats()->m_nStamina : nullptr; }),
      Count("maxmp", InputLimits::maxWill, 10.0f, [] { return Stats() ? &Stats()->m_nMaxStamina : nullptr; }),

      FnBlock("~gold", 0, Gold),
      Count("gold", InputLimits::maxGold, 100.0f, [] { return Stats() ? &Stats()->m_nMoney : nullptr; }),

      FnToggle("jump", cheats, [] { return NGlobalConsole::EnableHeroJump; },
               [](bool on) {
                 NGlobalConsole::EnableHeroJump = on;
                 RememberToggle(RT_HERO_JUMP, on);
               }),
      FnToggle("sprint", cheats, [] { return NGlobalConsole::EnableHeroSprint; },
               [](bool on) {
                 NGlobalConsole::EnableHeroSprint = on;
                 RememberToggle(RT_HERO_SPRINT, on);
               }),
      When([] { return Game::World() && Game::World()->GetBulletTime(); },
           FnToggle("slowmo", cheats, SlowmotionOn,
                    [](bool on) {
                      CWorld *world = Game::World();
                      if (CBulletTimeManager *time = world ? world->GetBulletTime() : nullptr) {
                        time->m_bActive = on;
                        FableMenu::ms_bSlowmotion = on;
                      }
                    })),

      When([] { return Stats() && CodePatches::Available(CodePatches::WalkMovement); },
           FnChoice("movetype", flags,
                    [] {
                      return std::vector<std::string>{
                          GetLang().ReadString("Haste", "haste_move_type_default", "Default"),
                          GetLang().ReadString("Haste", "haste_move_type_walk", "Walk Movement"),
                          GetLang().ReadString("Haste", "haste_move_type_jog", "Jog Movement"),
                          GetLang().ReadString("Haste", "haste_move_type_run", "Run Movement")};
                    },
                    [] {
                      for (int i = 0; i < IM_ARRAYSIZE(movementTypes); i++)
                        if (movementTypes[i] == movementType)
                          return i;
                      return 0;
                    },
                    [](int index) {
                      movementType = movementTypes[index];
                      SetMovementType(movementType);
                    })),
      Speed("mvslow", 0),
      Speed("mvwalk", 1),
      Speed("mvjog", 2),
      Speed("mvrun", 3),
      Speed("mvroll", 4),
      When(Has(TCI_HASTE), FnNumber("adr", flags, 0.1f, 10.0f, 0.1f, [] { return adrenaline; },
                                    [](float speed) {
                                      adrenaline = speed;
                                      WorldActions::QueueOnThing(Game::Hero(), [speed](CWorld *, CThing *hero) {
                                        CTCHaste *haste = (CTCHaste *)hero->GetTC(TCI_HASTE);
                                        if (!haste)
                                          return;
                                        haste->UnsetActionSpeedMultiplier(hero);
                                        haste->SetActionSpeedMultiplier(hero, speed);
                                      });
                                    })),

      Flag("canweapon", &CTCHero::m_bCanUseWeapons),
      Flag("canwill", &CTCHero::m_bCanUseWill),
      When(Has(TCI_PHYSICS), FnToggle("grav", flags, [] { return Physics()->IsGravityEnabled(); },
                                      [](bool on) {
                                        QueueOnTC<CTCPhysicsStandard>(
                                            Game::Hero(), TCI_PHYSICS,
                                            [on](CTCPhysicsStandard *physics) { physics->EnableGravity(on); });
                                      })),
      FnToggle("coll", flags, [] { return NGlobalConsole::EnableHeroThingCollision; },
               [](bool on) { NGlobalConsole::EnableHeroThingCollision = on; }),
      When(Has(TCI_PHYSICS), FnToggle("physon", flags, [] { return Physics()->IsPhysicsEnabled(); },
                                      [](bool on) {
                                        QueueOnTC<CTCPhysicsStandard>(
                                            Game::Hero(), TCI_PHYSICS,
                                            [on](CTCPhysicsStandard *physics) { physics->EnablePhysics(on); });
                                      })),
      FnButton("inoff", FnInGame | FnConfirm,
               [] {
                 WorldActions::Queue([](CWorld *) {
                   if (CPlayer *player = Game::MainPlayer())
                     player->DisableInput();
                 });
               }),
      FnButton("inon", flags,
               [] {
                 WorldActions::Queue([](CWorld *) {
                   if (CPlayer *player = Game::MainPlayer())
                     player->EnableInput();
                 });
               }),

      Placed("pos", false, [](ThingTransform::State &state) -> CVector & { return state.position; }),
      When([] { return Physics() != nullptr; },
           FnVector("vel", flags,
                    [](float *out) { memcpy(out, Physics()->GetVelocity(), sizeof(CVector)); },
                    [](const float *typed) {
                      CVector velocity;
                      velocity.X = typed[0];
                      velocity.Y = typed[1];
                      velocity.Z = typed[2];
                      if (Physics() && ThingTransform::Valid(velocity))
                        *Physics()->GetVelocity() = velocity;
                    })),
      Placed("fwd", true, [](ThingTransform::State &state) -> CVector & { return state.orientation.Forward; }),
      Placed("up", true, [](ThingTransform::State &state) -> CVector & { return state.orientation.Up; }),

      Stat("sndmul", 0.1f, &CTCHeroStats::m_fSoundRadiusMultiplier),
      Stat("vismul", 0.1f, &CTCHeroStats::m_fVisibilityMultiplier),
      Stat("chicken", 1.0f, &CTCHeroStats::m_fMaxChickenThrow),
      Mark("sexdone", &CTCHeroStats::m_bHadScriptedSex),
      Mark("gaydone", &CTCHeroStats::m_bHadScriptedGaySex),

      FnBlock("~orbs", 0, Orbs),
      Count("xpg", InputLimits::maxExperience, 1000.0f, [] { return Experience(-1); }),
      Count("xps", InputLimits::maxExperience, 1000.0f, [] { return Experience(EXPERIENCE_STRENGTH); }),
      Count("xpw", InputLimits::maxExperience, 1000.0f, [] { return Experience(EXPERIENCE_WILL); }),
      Count("xpk", InputLimits::maxExperience, 1000.0f, [] { return Experience(EXPERIENCE_SKILL); }),
      // the weight of a catch is counted from it
      Count("fishlvl", 100, 1.0f, FishingLevel),
      When(FishWeight::Supported, FnToggle("fishset", flags, FishWeight::Enabled, FishWeight::SetEnabled)),
      When(FishWeight::Supported,
           FnNumber("fishwgt", flags, 1.0f, 10000.0f, 10.0f, [] { return (float)FishWeight::Weight(); },
                    [](float value) { FishWeight::SetWeight(InputLimits::Clamp((int)value, 1, 10000)); })),

      FnBlock("~moral", 0, Moral),
      Morality(),

      RenownLevel(),
      FnNumber("renpts", flags, 0.0f, 1000000.0f, 100.0f, [] { return (float)renownToGive; },
               [](float value) { renownToGive = (int)value; }),
      Picker("rengive", flags, GiveRenown),
      Count("rentotal", 10000000, 10.0f, [] { return Stats() ? &Stats()->m_nRenownTotal : nullptr; }),
      Count("reninlvl", 10000000, 10.0f, [] { return Stats() ? &Stats()->m_nRenownPointsInLevel : nullptr; }),

      Picker("title", flags, Title),

      Age(),
      When(
          [] {
            float min = 0.0f, max = 0.0f;
            return HeroTC<CTCHeroMorph>(TCI_APPEARANCE_MORPH) && HeroProgress::AgeRange(min, max);
          },
          FnToggle("teen", flags, [] { return HeroTC<CTCHeroMorph>(TCI_APPEARANCE_MORPH)->m_bKid; },
                   [](bool on) { HeroProgress::RequestTeenager(on); })),
  });
  RegisterHeroAbilities();
  RegisterHeroLooks();
}
