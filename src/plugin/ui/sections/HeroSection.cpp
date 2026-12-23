#include "Sections.h"
#include "HeroCommon.h"
#include "../../FishForecast.h"
#include "../../FishWeight.h"
#include "../../ConsumeItem.h"
#include "../../GiveAllItems.h"
#include "../../menu/ItemParts.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "../../CodePatches.h"
#include "../../HeroProgress.h"
#include "../../menu/HeroParts.h"
#include "../../menu/MenuCommon.h"
#include "../../menu/SearchList.h"

// State and progress of the hero

namespace {

const unsigned flags = FnInGame | FnPinnable;

int renownToGive = 1000;
float adrenaline = 1.0f;

// the number and its limit on one line, a bar under them
void Vital(const char *now, const char *limit, const char *infinite, const ImVec4 &color) {
  const MenuFunction *value = FindFunction(now), *top = FindFunction(limit), *endless = FindFunction(infinite);
  if (!value || !top)
    return;
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const float field = ImGui::GetFontSize() * 6.5f, gap = ImGui::GetStyle().ItemSpacing.x;
  const std::string &of = NewMenuText("NewMenu", "of");
  const float controls = 2 * field + ImGui::CalcTextSize(of.c_str()).x + 2 * gap;

  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(NewMenuText("Functions", now).c_str());
  ImGui::SameLine();
  ImGui::SetCursorPosX((std::max)(ImGui::GetCursorPosX(), left + width - controls));
  ImGui::SetNextItemWidth(field);
  DrawRow(*value, RowLook::Control);
  ImGui::SameLine();
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("%s", of.c_str());
  ImGui::SameLine();
  ImGui::SetNextItemWidth(field);
  DrawRow(*top, RowLook::Control);

  float part = 0.0f;
  if (CThing *hero = Game::Hero()) {
    const bool health = value->id == "hp";
    const float current = health ? hero->m_fHealth : !value->ready || value->ready() ? value->getNumber() : 0.0f;
    const float most = health ? hero->m_fMaxHealth : !top->ready || top->ready() ? top->getNumber() : 0.0f;
    part = endless && endless->getBool() ? 1.0f : most > 0.0f ? current / most : 0.0f;
  }
  Bar(part, color, {width, ImGui::GetFontSize() * 0.55f});
}

void Vitals(const std::string &) {
  Vital("hp", "maxhp", "inf_hp", {0.812f, 0.267f, 0.212f, 1.0f});
  Vital("mp", "maxmp", "inf_will", {0.290f, 0.561f, 0.847f, 1.0f});
}

void AddGold(int amount) {
  if (CTCHeroStats *stats = Stats())
    stats->m_nMoney = InputLimits::Clamp(stats->m_nMoney + amount, 0, InputLimits::maxGold);
}

// what the hero has, with quick additions beside it
void Gold(const std::string &) {
  const MenuFunction *gold = FindFunction("gold");
  if (!gold)
    return;
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const float field = ImGui::GetFontSize() * 10.0f, gap = ImGui::GetStyle().ItemSpacing.x;
  const char *const little = "+1 000", *const much = "+10 000";
  const float controls = ButtonWidth(little, ButtonLook::Small) + ButtonWidth(much, ButtonLook::Small) + field + 2 * gap;

  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(NewMenuText("NewMenu", "gold_has").c_str());
  ImGui::SameLine();
  ImGui::SetCursorPosX((std::max)(ImGui::GetCursorPosX(), left + width - controls));
  ImGui::BeginDisabled(!Stats());
  // small ones stand in the middle of the line
  const float line = ImGui::GetCursorPosY();
  const float down = (ImGui::GetFrameHeight() - ImGui::GetTextLineHeight() - 6.0f) / 2;
  ImGui::SetCursorPosY(line + down);
  if (StyledButton(little, ButtonLook::Small))
    AddGold(1000);
  ImGui::SameLine();
  ImGui::SetCursorPosY(line + down);
  if (StyledButton(much, ButtonLook::Small))
    AddGold(10000);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::SetCursorPosY(line);
  ImGui::SetNextItemWidth(field);
  DrawRow(*gold, RowLook::Control);
}

// the four kinds of experience as cards with their orbs
void Orbs(const std::string &) {
  static const struct {
    const char *id, *name;
    ImU32 color;
  } orbs[] = {{"xpg", "orb_general", IM_COL32(95, 199, 101, 255)},
              {"xps", "orb_strength", IM_COL32(224, 85, 63, 255)},
              {"xpk", "orb_skill", IM_COL32(232, 195, 62, 255)},
              {"xpw", "orb_will", IM_COL32(77, 155, 232, 255)}};
  const float gap = ImGui::GetStyle().ItemSpacing.x, font = ImGui::GetFontSize();
  const float width = (ImGui::GetContentRegionAvail().x - gap) / 2, pad = font * 0.7f;
  const float height = 2 * pad + font + ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeight();
  const ImVec2 corner = ImGui::GetCursorScreenPos();
  for (int i = 0; i < IM_ARRAYSIZE(orbs); i++) {
    const MenuFunction *fn = FindFunction(orbs[i].id);
    if (!fn)
      continue;
    const ImVec2 at = {corner.x + (i % 2) * (width + gap), corner.y + (i / 2) * (height + gap)};
    ImDrawList *list = ImGui::GetWindowDrawList();
    list->AddRectFilled(at, {at.x + width, at.y + height}, ImGui::GetColorU32(ThemeColor::field), 9.0f);
    list->AddRect(at, {at.x + width, at.y + height}, ImGui::GetColorU32(ThemeColor::line), 9.0f);
    const ImVec2 dot = {at.x + pad + font * 0.45f, at.y + pad + font * 0.5f};
    const ImU32 color = orbs[i].color;
    list->AddCircleFilled(dot, font * 0.72f, (color & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 40));
    list->AddCircleFilled(dot, font * 0.45f, color);
    list->AddCircleFilled({dot.x - font * 0.15f, dot.y - font * 0.17f}, font * 0.13f, IM_COL32(255, 255, 255, 150));
    list->AddText({at.x + pad + font * 1.4f, at.y + pad}, ImGui::GetColorU32(ImGuiCol_Text),
                  NewMenuText("NewMenu", orbs[i].name).c_str());
    ImGui::SetCursorScreenPos({at.x + pad, at.y + pad + font + ImGui::GetStyle().ItemSpacing.y});
    ImGui::SetNextItemWidth(width - 2 * pad);
    DrawRow(*fn, RowLook::Control);
  }
  ImGui::SetCursorScreenPos(corner);
  ImGui::Dummy({2 * width + gap, 2 * height + gap});
}

void Moral(const std::string &) {
  if (const MenuFunction *fn = FindFunction("moral"))
    DrawRow(*fn, RowLook::Moral);
}

const char *FishText(const char *key) { return NewMenuText("NewMenu", key).c_str(); }

std::string FishName(const std::string &internal) {
  auto translated = findValue(object_dir, internal);
  return isPairEmpty(translated) ? internal : translated.second.translate;
}

void Factor(const char *key, float value, float amount = -1.0f) {
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::TextUnformatted(FishText(key));
  ImGui::TableNextColumn();
  if (amount >= 0)
    ImGui::Text("x%.3f  (%.0f%%)", value, amount * 100.0f);
  else
    ImGui::Text("x%.3f", value);
}

// how the game will count the weight of the next fish
void FishCast(const std::string &) {
  if (!ImGui::TreeNode(FishText("fish_forecast")))
    return;
  const FishForecast::State state = FishForecast::Get();
  if (!state.ready) {
    ImGui::TextDisabled("%s", FishText("fish_no_data"));
    ImGui::TreePop();
    return;
  }
  ImGui::PushTextWrapPos();
  ImGui::TextUnformatted(FishText("fish_formula"));
  if (!state.region)
    ImGui::TextUnformatted(FishText("fish_no_region"));
  if (FishWeight::Enabled())
    ImGui::Text("%s: %d", FishText("fish_own"), FishWeight::Weight());
  ImGui::PopTextWrapPos();

  if (ImGui::BeginTable("##factors", 2, ImGuiTableFlags_SizingFixedFit)) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(FishText("fish_level"));
    ImGui::TableNextColumn();
    ImGui::Text("%d", state.fishing);
    Factor("fish_rain", state.rainMult, state.rain);
    Factor("fish_snow", state.snowMult, state.snow);
    Factor("fish_mist", state.mistMult, state.mist);
    Factor("fish_place", state.placeMult);
    Factor("fish_region", state.regionMult);
    Factor("fish_total", state.total);
    ImGui::EndTable();
  }

  if (state.fish.empty())
    ImGui::TextUnformatted(FishText("fish_none"));
  else if (ImGui::BeginTable("##fish", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn(FishText("fish_kind"));
    ImGui::TableSetupColumn(FishText("fish_kind_level"));
    ImGui::TableSetupColumn(FishText("fish_weight"));
    ImGui::TableHeadersRow();
    for (const FishForecast::Fish &fish : state.fish) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(FishName(fish.name).c_str());
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", fish.name.c_str());
      ImGui::TableNextColumn();
      ImGui::Text("%d", fish.level);
      ImGui::TableNextColumn();
      ImGui::Text("%d - %d", fish.weight.low, fish.weight.high);
    }
    ImGui::EndTable();
  }
  ImGui::TreePop();
}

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

void HeroCopy(const std::string &) {
  CThing *hero = Game::Hero();
  if (!hero)
    return;
  if (MenuButton(NewMenuText("NewMenu", "card_copy").c_str()))
    CopyThing(hero);
  ImGui::SameLine();
  if (MenuButton(NewMenuText("NewMenu", "card_paste").c_str()))
    PasteThing(hero);
}

void GiveRenown() {
  const std::string &name = NewMenuText("Functions", "rengive");
  CTCHeroStats *stats = Stats();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                       ButtonWidth(name.c_str(), ButtonLook::Plain));
  ImGui::BeginDisabled(!stats || !HeroProgress::Available() || HeroProgress::Busy());
  if (MenuButton(name.c_str()))
    HeroProgress::RequestRenown(renownToGive);
  ImGui::EndDisabled();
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

MenuFunction Drunkenness() {
  MenuFunction fn = FnSlider("drunk", flags, 0.0f, 1.0f, 0.05f,
                             [] { return Stats()->GetDrunkenness(); },
                             [](float level) {
                               if (CTCHeroStats *stats = Stats())
                                 stats->SetDrunkenness(level);
                             });
  // above the game's own limit the hero is sick at once
  fn.range = [](float &min, float &max) {
    if (CTCHeroStats *stats = Stats()) {
      min = 0.0f;
      max = stats->GetMaxDrunkenness();
    }
  };
  fn.ready = Has(TCI_HERO_STATS);
  return fn;
}

// Food and potions of the give lists, the rest of them is not for eating
bool Edible(int index) {
  const GiveItemSpec &item = giveItems[index];
  if (item.kind != kindProduce && item.kind != kindPotions)
    return false;
  for (const char *other : {"SACK", "KEG", "CRATE"}) {
    if (strstr(item.name, other))
      return false;
  }
  return true;
}

void Eat() {
  static int chosen = -1;
  const std::string &button = NewMenuText("NewMenu", "eat_use");
  const float width = ButtonWidth(button.c_str(), ButtonLook::Plain);
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - width - ImGui::GetStyle().ItemSpacing.x);
  SearchPick pick;
  if (SearchCombo("##eat", chosen < 0 ? "" : GiveItemShownName(chosen), [](SearchRows &rows) {
        for (int i = 0; i < IM_ARRAYSIZE(giveItems); i++) {
          if (Edible(i))
            AddSearchRow(rows, i, GiveItemShownName(i));
        }
      }, chosen, pick))
    chosen = pick.id;
  ImGui::SameLine();
  ImGui::BeginDisabled(chosen < 0 || !Game::Hero());
  if (MenuButton(button.c_str())) {
    const char *object = giveItems[chosen].name;
    WorldActions::QueueOnThing(Game::Hero(), [object](CWorld *, CThing *hero) { ConsumeItem::Use(hero, object); });
  }
  ImGui::EndDisabled();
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
      FnBlock("~herocopy", FnInGame, HeroCopy),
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
      When(FishForecast::Supported, FnBlock("~fishcast", 0, FishCast)),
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

      Picker("eat", flags, Eat),
      FnToggle("drink_anim", cheats, [] { return SettingsMgr->bDrinkAnimation; },
               [](bool on) {
                 SettingsMgr->bDrinkAnimation = on;
                 SettingsMgr->SaveDrinkAnimation();
               }),
      FnToggle("beer_quick", cheats, [] { return SettingsMgr->bQuickBeer; },
               [](bool on) {
                 SettingsMgr->bQuickBeer = on;
                 SettingsMgr->SaveQuickBeer();
               }),
      Picker("title", flags, Title),

      Age(),
      Drunkenness(),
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
