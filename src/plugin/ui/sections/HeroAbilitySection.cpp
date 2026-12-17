#include "Sections.h"
#include "HeroCommon.h"
#include "../NameHint.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Widgets.h"
#include <cmath>
#include "../Theme.h"
#include "../../AbilityTuning.h"
#include "../../CodePatches.h"
#include "../../ExperienceRows.h"
#include "../../ExpressionTuning.h"
#include "../../GhostCreatures.h"
#include "../../ItemIcons.h"
#include "../../Settings.h"
#include "../../ShieldSound.h"
#include "../../ShieldSoundRule.h"
#include "../SoundList.h"
#include "../../Sounds.h"
#include "../../ShieldThorns.h"
#include "../../ShieldThornsRule.h"
#include "../../SpellEffects.h"
#include "../../menu/HeroParts.h"
#include "../../menu/SearchList.h"
#include <algorithm>
#include <map>

// Abilities and expressions of the hero

namespace {

const unsigned flags = FnInGame | FnPinnable;

// the level up rows spend and return experience as the game does
bool spend = false;
// the ability whose strength is shown
int tuned = 0;
// the spell whose strength is unfolded in its list
int unfolded = -1;
// the tab of the game's expression window each expression is on: talk, fame,
// character, stealth
const int expressionType[HeroAbilities::numExpressions] = {
    0, 0, 3, 3, 3, 0, 0, 0, 0, 0, 0, 1, 1, 2, 1, 1, 1, 2, 2, 0, 0, 1, 0, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2};
// the effect picked to be swapped, and whether there was no room for it
int effect = 0;
bool swapsFull = false;

const char *const groupIds[ExperienceRows::numGroups] = {
    "str", "skill", "power", "attack", "surround", "physical", "other"};

// the abilities of a group, in the order of the game's window
std::vector<int> GroupAbilities(int group) {
  std::vector<int> abilities;
  for (const ExperienceRows::Row &row : ExperienceRows::rows)
    if (!row.stat && row.group == group)
      abilities.push_back(row.index);
  return abilities;
}

int FindGroup(const std::string &id) {
  for (int group = 0; group < ExperienceRows::numGroups; group++)
    if (id == groupIds[group])
      return group;
  return -1;
}

const char *LevelText(const char *key) { return NewMenuText("NewMenu", key).c_str(); }

void Heading(const std::string &text) {
  ImGui::Spacing();
  ImGui::PushFont(HeadingFont());
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopFont();
}

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

const std::string &Unavailable() {
  return GetLang().ReadString("Spell", "spell_fx_unavailable", "Not available in this version of the game.");
}

// the own sound of the shield, then the looped ones of the list
std::vector<std::string> ShieldSounds() {
  std::vector<std::string> names = {NewMenuText("NewMenu", "shield_own")};
  for (const SoundList::Row *row : SoundList::Looped())
    names.push_back(row->shown);
  return names;
}

int ShieldChosen() {
  if (SettingsMgr->sShieldSound.empty())
    return 0;
  const std::vector<const SoundList::Row *> &looped = SoundList::Looped();
  for (int i = 0; i < (int)looped.size(); i++)
    if (looped[i]->tag == SettingsMgr->sShieldSound)
      return i + 1;
  return -1;
}

void ChooseShield(int index) {
  const std::vector<const SoundList::Row *> &looped = SoundList::Looped();
  if (index < 0 || index > (int)looped.size())
    return;
  SettingsMgr->sShieldSound = index ? looped[index - 1]->tag : "";
  SettingsMgr->SaveShieldSound();
}

// the sound that is being listened to in the open list
std::string previewed;
char soundQuery[96] = {};

void Preview(const std::string &tag) {
  if (!previewed.empty())
    Sounds::Stop(previewed);
  previewed = tag;
  if (!tag.empty())
    Sounds::Play(tag, true);
}

void ShieldSoundList(const std::string &) {
  const int chosen = ShieldChosen();
  const std::string shown = chosen == 0 ? NewMenuText("NewMenu", "shield_own")
                            : chosen > 0 ? SoundList::Looped()[chosen - 1]->shown
                                         : SoundRule::EnglishName(SettingsMgr->sShieldSound);
  ImGui::SetNextWindowSizeConstraints({ImGui::GetFontSize() * 26.0f, 0.0f}, {FLT_MAX, FLT_MAX});
  if (!ImGui::BeginCombo("##shieldsound", shown.c_str(), ImGuiComboFlags_HeightLargest)) {
    Preview(std::string());
    return;
  }
  if (ImGui::IsWindowAppearing()) {
    soundQuery[0] = '\0';
    ImGui::SetKeyboardFocusHere();
  }
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##find", NewMenuText("NewMenu", "snd_search").c_str(), soundQuery, sizeof(soundQuery));
  if (ImGui::Selectable(NewMenuText("NewMenu", "shield_own").c_str(), chosen == 0))
    ChooseShield(0);

  const std::string &play = NewMenuText("NewMenu", "snd_play"), &stop = NewMenuText("NewMenu", "snd_stop");
  const float width = (std::max)(ImGui::CalcTextSize(play.c_str()).x, ImGui::CalcTextSize(stop.c_str()).x) +
                      ImGui::GetStyle().FramePadding.x * 2;
  const std::string lowered = ToLowerUTF8(soundQuery);
  const std::vector<const SoundList::Row *> &looped = SoundList::Looped();
  ImGui::BeginChild("##sounds", {0.0f, ImGui::GetFontSize() * 18.0f});
  for (int i = 0; i < (int)looped.size(); i++) {
    const SoundList::Row &row = *looped[i];
    if (!SoundRule::Matches(row.search, lowered))
      continue;
    ImGui::PushID(row.tag.c_str());
    const bool playing = previewed == row.tag;
    ImGui::BeginDisabled(!playing && !Sounds::Available(row.tag));
    if (StyledButton((playing ? stop : play).c_str(), ButtonLook::Small, {width, ImGui::GetFrameHeight()}))
      Preview(playing ? std::string() : row.tag);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    if (ImGui::Selectable(row.shown.c_str(), i + 1 == chosen)) {
      ChooseShield(i + 1);
      // the list is in the child, it does not close on its own
      ImGui::CloseCurrentPopup();
    }
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("%s\n%s", row.english.c_str(), row.tag.c_str());
    ImGui::PopID();
  }
  ImGui::EndChild();
  ImGui::EndCombo();
}

MenuFunction ShieldSoundFunction(unsigned flags) {
  MenuFunction fn = FnChoice("shieldsound", flags, ShieldSounds, ShieldChosen, ChooseShield);
  fn.draw = ShieldSoundList;
  return fn;
}

// The options that belong to one ability
void OwnOptions() {
  if (tuned == HeroAbilities::shieldSpell) {
    DrawFunction("shieldmute");
    DrawFunction("shieldsound");
    DrawFunction("shieldvol");
    DrawFunction("thorns");
    DrawFunction("thornspct");
  }
  if (tuned == HeroAbilities::summonSpell) {
    DrawFunction("summonwho");
    DrawFunction("keepsummon");
  }
  if (tuned == HeroAbilities::assassinRush)
    DrawFunction("norush");
  if (tuned == HeroAbilities::ghostSword && AbilityTuning::CanSummon())
    DrawFunction("ghostwho");
}

// the text of the game that names a spell, and what it says in English; the player's
// own lists name some of them differently
struct SpellText {
  const char *key;
  const char *text;
};
const SpellText spellTexts[HeroAbilities::numAbilities] = {
    {"TEXT_GUI_HERO_ABILITY_FORCE_PUSH", "Force Push"},
    {"TEXT_GUI_HERO_ABILITY_SLOW_TIME", "Slow Time"},
    {"TEXT_GUI_HERO_ABILITY_ENFLAME_SPELL", "Enflame"},
    {"TEXT_GUI_HERO_ABILITY_PHYSICAL_SHIELD_SPELL", "Physical Shield"},
    {"TEXT_GUI_HERO_ABILITY_TURNCOAT_SPELL", "Turncoat"},
    {"TEXT_GUI_HERO_ABILITY_DRAIN_LIFE_SPELL", "Drain Life"},
    {"TEXT_GUI_HERO_ABILITY_RAISE_DEAD_SPELL", "Raise Dead"},
    {"TEXT_GUI_HERO_ABILITY_BERSERK_SPELL", "Berserk"},
    {"TEXT_GUI_HERO_ABILITY_DOUBLE_STRIKE_SPELL", "Multi Strike"},
    {"TEXT_GUI_HERO_ABILITY_SUMMON_SPELL", "Summon"},
    {"TEXT_GUI_HERO_ABILITY_LIGHTNING_SPELL", "Lightning"},
    {"TEXT_GUI_HERO_ABILITY_BATTLE_CHARGE", "Battle Charge"},
    {"TEXT_GUI_HERO_ABILITY_ASSASSIN_RUSH", "Assassin Rush"},
    {"TEXT_GUI_HERO_ABILITY_HEAL_LIFE_SPELL", "Heal Life"},
    {"TEXT_GUI_HERO_ABILITY_GHOST_SWORD_SPELL", "Ghost Sword"},
    {"TEXT_GUI_HERO_ABILITY_FIREBALL_SPELL", "Fireball"},
    {"TEXT_GUI_HERO_ABILITY_MULTI_ARROW", "Multi Arrow"},
    {"TEXT_GUI_HERO_ABILITY_DIVINE_WRATH_SPELL", "Divine Fury"},
    {"TEXT_GUI_HERO_ABILITY_UNHOLY_POWER_SPELL", "Infernal Wrath"},
};

std::string SpellOriginal(int ability) {
  return NameHint::Quoted(spellTexts[ability].key);
}

// the cut spell stands in the lists only with the hidden ones
bool Listed(int ability) { return ability != 6 || !HideCrashing(); }

// the abilities the choice list shows
std::vector<int> Listing() {
  std::vector<int> listed;
  for (int i = 0; i < HeroAbilities::numAbilities; i++)
    if (Listed(i))
      listed.push_back(i);
  return listed;
}

// the icon of the dummy item the game has for an ability or an expression
void EntryIcon(const char *object) {
  static std::map<std::string, int> defs;
  const float size = ImGui::GetFrameHeight();
  int def = defs[object];
  if (!def) {
    if (CGameDefinitionManager *manager = CGameDefinitionManager::GetDefinitionManager()) {
      CCharString name((char *)object);
      def = defs[object] = manager->GetDefGlobalIndexFromName(&name);
    }
  }
  ItemIcons::Icon icon;
  if (ItemIcons::Get(def, icon))
    ImGui::Image(icon.texture, {size, size}, {icon.u0, icon.v0}, {icon.u1, icon.v1});
  else
    ImGui::Dummy({size, size});
  ImGui::SameLine();
}

float LearnWidth() {
  const float button = ButtonWidth(LevelText("learn"), ButtonLook::Plain);
  return (std::max)(button, ImGui::CalcTextSize(LevelText("learned")).x);
}

// "Learn" or "learned" at the right of a row, true when clicked
bool LearnMark(bool learned) {
  ImGui::SameLine();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - LearnWidth());
  if (!learned)
    return MenuButton(LevelText("learn"), {LearnWidth(), 0.0f});
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("%s", LevelText("learned"));
  return false;
}

// the numbers of an ability at one of its levels
void StrengthRows(int ability) {
  using namespace AbilityValues;
  static int shownFor = -1, level = 0;
  // opens at the level the hero has
  if (shownFor != ability) {
    shownFor = ability;
    const HeroAbilities::State state = HeroAbilities::GetState();
    const int has = state.available ? state.level[ability] + 1 : 1;
    level = (std::max)(0, (std::min)(has, numLevels) - 1);
  }

  bool perLevel = false;
  for (int param = 0; param < AbilityTuning::ParamCount(); ++param)
    perLevel = perLevel || (AbilityTuning::Ability(param) == ability && AbilityTuning::Usable(param) &&
                            AbilityTuning::Levels(param) > 1);
  if (perLevel) {
    static const std::vector<std::string> levels = {"1", "2", "3", "4"};
    const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(LevelText("lvl_strength_at"));
    ImGui::SameLine();
    ImGui::SetCursorPosX(left + width - SegmentedWidth(levels));
    Segmented("##level", levels, &level);
    NewMenu::SetHintOnHover(LevelText("lvl_strength_at"),
                            GetLang().ReadString("Abilities", "help",
                                "Counts from the next use of the ability, for enemies who use it too. Remembered after a restart. Ctrl+click a slider to type any number: very large ones can hang or crash the game."));
  }

  for (int param = 0; param < AbilityTuning::ParamCount(); ++param) {
    if (AbilityTuning::Ability(param) != ability || !AbilityTuning::Usable(param))
      continue;
    const int at = level < AbilityTuning::Levels(param) ? level : 0;
    const bool whole = AbilityTuning::Whole(param);
    const char *format = whole ? "%.0f" : "%.2f";
    float value = AbilityTuning::Value(param, at);
    const float original = AbilityTuning::Original(param, at);

    ImGui::PushID(param * numLevels + at);
    const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
    const float slider = (std::min)(ImGui::GetFontSize() * 10.0f, width * 0.45f);
    const float number = ImGui::GetFontSize() * 3.5f;
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(left + width - slider - number - ImGui::GetStyle().ItemSpacing.x * 2);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {ImGui::GetStyle().ItemSpacing.x, 0.0f});
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(GetLang().ReadString("Abilities", AbilityTuning::Key(param),
                                                AbilityTuning::Name(param)).c_str());
    if (value != original) {
      char text[32];
      snprintf(text, sizeof(text), format, original);
      ImGui::TextDisabled("%s %s", GetLang().ReadString("Abilities", "original", "In the game").c_str(), text);
    }
    ImGui::PopStyleVar();
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();

    ImGui::SameLine();
    ImGui::SetCursorPosX(left + width - slider - number);
    ImGui::SetNextItemWidth(slider);
    if (FilledSlider("##value", &value, AbilityTuning::SliderMin(param), AbilityTuning::SliderMax(param), true))
      AbilityTuning::Choose(param, at, whole ? floorf(value + 0.5f) : value);
    if (ImGui::IsItemDeactivatedAfterEdit())
      AbilityTuning::Save(param, at);
    ImGui::SameLine();
    ImGui::Text(format, value);
    ImGui::PopID();
  }
}

// what an unfolded spell can be tuned in, marked by a line at its side
void SpellStrength() {
  const ImVec2 top = ImGui::GetCursorScreenPos();
  ImGui::Indent();
  if (AbilityTuning::Failed()) {
    Note(Unavailable());
    OwnOptions();
  } else if (AbilityTuning::Ready()) {
    StrengthRows(tuned);
    OwnOptions();
    if (const MenuFunction *reset = FindFunction("abreset"))
      DrawRow(*reset, RowLook::Small);
  }
  ImGui::Unindent();
  const float bottom = ImGui::GetItemRectMax().y;
  ImGui::GetWindowDrawList()->AddLine({top.x + 2.0f, top.y}, {top.x + 2.0f, bottom},
                                      ImGui::GetColorU32(AccentColor()), 2.0f);
}

// The spells of one group: each can be learned, and unfolds into its strength
void Spells(const std::string &id) {
  const int group = FindGroup(id);
  if (!Game::Hero() || group < 0)
    return;
  // unfold the ability an option asked for belongs to
  if (NewMenu::Flashing("summonwho") || NewMenu::Flashing("keepsummon"))
    unfolded = tuned = HeroAbilities::summonSpell;
  if (NewMenu::Flashing("shieldmute") || NewMenu::Flashing("shieldsound") || NewMenu::Flashing("shieldvol") ||
      NewMenu::Flashing("thorns") || NewMenu::Flashing("thornspct"))
    unfolded = tuned = HeroAbilities::shieldSpell;
  if (NewMenu::Flashing("norush"))
    unfolded = tuned = HeroAbilities::assassinRush;
  if (NewMenu::Flashing("ghostwho"))
    unfolded = tuned = HeroAbilities::ghostSword;
  const std::vector<int> abilities = GroupAbilities(group);
  if (NewMenu::Flashing("abreset") &&
      std::find(abilities.begin(), abilities.end(), unfolded) == abilities.end())
    unfolded = tuned = abilities.front();

  const auto state = HeroAbilities::GetState();
  const auto names = EntryNames(HeroAbilities::abilities, HeroAbilities::numAbilities);
  for (const int i : abilities) {
    ImGui::PushID(i);
    EntryIcon(HeroAbilities::abilities[i].object);
    // the changed ones are marked
    const std::string name = AbilityTuning::AnyChosen(i) ? names[i] + " *" : names[i];
    const float width = ImGui::GetContentRegionAvail().x - LearnWidth() - ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, {0.0f, 0.5f});
    if (ImGui::Selectable(name.c_str(), unfolded == i, ImGuiSelectableFlags_None,
                          {(std::max)(1.0f, width), ImGui::GetFrameHeight()})) {
      unfolded = unfolded == i ? -1 : i;
      tuned = i;
    }
    ImGui::PopStyleVar();
    NameHint::Show(SpellOriginal(i), names[i]);
    if (i == abilities.front())
      NewMenu::MarkRow("ability");
    if (state.available) {
      ImGui::BeginDisabled(state.busy);
      if (LearnMark(state.ability[i]))
        HeroAbilities::RequestAbility(i, true);
      ImGui::EndDisabled();
    }
    if (unfolded == i) {
      // the choice of the ability may have been used elsewhere since
      tuned = i;
      SpellStrength();
    }
    ImGui::PopID();
  }
}

// every ability of the hero, to be learned
void Learn(const std::string &) {
  if (!Game::Hero())
    return;
  DrawFunction("learnall");
  const auto state = HeroAbilities::GetState();
  if (!state.available)
    return;
  const auto names = EntryNames(HeroAbilities::abilities, HeroAbilities::numAbilities);
  ImGui::BeginDisabled(state.busy);
  for (int i = 0; i < HeroAbilities::numAbilities; i++) {
    if (!Listed(i))
      continue;
    ImGui::PushID(i);
    EntryIcon(HeroAbilities::abilities[i].object);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(names[i].c_str());
    NameHint::Show(SpellOriginal(i), names[i]);
    if (LearnMark(state.ability[i]))
      HeroAbilities::RequestAbility(i, true);
    ImGui::PopID();
  }
  ImGui::EndDisabled();
}

void Effects() {
  Heading(GetLang().ReadString("Spell", "spell_fx_text", "Ability effects"));
  if (!SpellEffects::Install()) {
    Note(Unavailable());
    return;
  }
  Note(GetLang().ReadString("Spell", "spell_fx_help",
      "Use an ability: its effects show up in the first list. Pick one and the effect to show instead. Only the look changes, damage stays the same. Swaps are remembered after a restart."));
  DrawFunction("fxsrc");
  DrawFunction("fxdst");
  DrawFunction("fxclear");
  if (swapsFull)
    Note(GetLang().ReadString("Spell", "spell_fx_full", "Too many swaps: restore one first."));
  DrawSwapList(swapsFull);
}


const char *const groupKeys[ExperienceRows::numGroups] = {
    "lvl_strength", "lvl_skill", "lvl_will", "lvl_attack", "lvl_surround", "lvl_physical", "lvl_other"};
const char *const statKeys[HeroAbilities::numStats] = {
    "lvl_physique", "lvl_health", "lvl_toughness", "lvl_speed", "lvl_accuracy",
    "lvl_stealth",  nullptr,      nullptr,         nullptr,     "lvl_power"};

void LevelRow(const HeroAbilities::Experience &experience, const ExperienceRows::Row &row,
              const std::string &name) {
  const HeroAbilities::Rank &rank = row.stat ? experience.stat[row.index] : experience.ability[row.index];
  ImGui::PushID(row.stat ? 100 + row.index : row.index);
  ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight() + ImGui::GetFontSize() * 0.6f);
  ImGui::TableNextColumn();
  if (!row.stat)
    EntryIcon(HeroAbilities::abilities[row.index].object);
  ImGui::AlignTextToFramePadding();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(name.c_str());
  ImGui::PopTextWrapPos();
  if (!row.stat)
    NameHint::Show(SpellOriginal(row.index), name);

  ImGui::TableNextColumn();
  ImGui::BeginDisabled(rank.level <= 0);
  if (MenuButton("-", {ImGui::GetFrameHeight(), 0.0f}))
    HeroAbilities::RequestStep(row.stat, row.index, -1, spend);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::Text("%d/%d", rank.level, rank.top);
  ImGui::SameLine();
  const bool payable = rank.category >= 0 && rank.category < 3 &&
      ExperienceRows::CanPay(rank.price, experience.pool[rank.category], experience.general);
  ImGui::BeginDisabled(rank.level >= rank.top || (spend && !payable));
  if (MenuButton("+", {ImGui::GetFrameHeight(), 0.0f}))
    HeroAbilities::RequestStep(row.stat, row.index, 1, spend);
  ImGui::EndDisabled();

  ImGui::TableNextColumn();
  if (rank.price >= 0)
    ImGui::Text("%d", rank.price);
  else
    ImGui::TextDisabled("%s", LevelText("lvl_max"));
  ImGui::PopID();
}

// whether the hero's experience can be shown, with the choice of spending it
bool LevelTop(const HeroAbilities::Experience &experience) {
  if (!experience.available) {
    Note(Unavailable());
    return false;
  }
  // the name, what turning it off means and yes or no at the right
  const float left = ImGui::GetCursorPosX(), width = ImGui::GetContentRegionAvail().x;
  const char *const answer = LevelText(spend ? "lvl_yes" : "lvl_no");
  ImGui::BeginGroup();
  ImGui::TextUnformatted(LevelText("lvl_spend"));
  ImGui::TextDisabled("%s", LevelText("lvl_free"));
  ImGui::EndGroup();
  ImGui::SameLine();
  ImGui::SetCursorPosX(left + width - ButtonWidth(answer, ButtonLook::Small));
  if (StyledButton(answer, spend ? ButtonLook::Active : ButtonLook::Small))
    spend = !spend;
  ImGui::Text("%s: %d", LevelText("lvl_general"), experience.general);
  return true;
}

// one page of the level up window: the rows of a group
void Levels(const std::string &id) {
  const int group = FindGroup(id);
  if (!Game::Hero() || group < 0)
    return;
  const auto state = HeroAbilities::GetState();
  if (!state.available)
    return;
  const HeroAbilities::Experience &experience = state.experience;
  if (!LevelTop(experience))
    return;

  // the categories of the game go in the order of the columns
  const int column = ExperienceRows::ColumnOf((ExperienceRows::Group)group);
  int spent = 0;
  for (const ExperienceRows::Row &row : ExperienceRows::rows) {
    const HeroAbilities::Rank &rank = row.stat ? experience.stat[row.index] : experience.ability[row.index];
    if (rank.category == column)
      spent += rank.spent;
  }
  ImGui::Text("%s: %d", LevelText("lvl_left"), experience.pool[column]);
  ImGui::Text("%s: %d", LevelText("lvl_spent"), spent);

  const auto names = EntryNames(HeroAbilities::abilities, HeroAbilities::numAbilities);
  ImGui::BeginDisabled(state.busy);
  ImGui::PushID(group);
  if (ImGui::BeginTable("##levels", 3)) {
    ImGui::TableSetupColumn(LevelText(groupKeys[group]), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("##level", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn(LevelText("lvl_price"), ImGuiTableColumnFlags_WidthFixed,
        ImGui::CalcTextSize("000000").x);
    ImGui::TableHeadersRow();
    for (const ExperienceRows::Row &row : ExperienceRows::rows)
      if (row.group == group)
        LevelRow(experience, row, row.stat ? LevelText(statKeys[row.index]) : names[row.index]);
    ImGui::EndTable();
  }
  ImGui::PopID();
  ImGui::EndDisabled();
}

// what stands over the pages of the level up window
void LevelHead(const std::string &) {
  if (!Game::Hero())
    return;
  DrawButtons({"learnall", "maxall"});
  const auto state = HeroAbilities::GetState();
  if (state.available) {
    ImGui::Spacing();
    if (LevelTop(state.experience))
      Note(LevelText("lvl_help"));
  }
}

void EffectSwaps(const std::string &) {
  if (Game::Hero())
    Effects();
}

// the expressions of one tab of the game's window
void Expressions(const std::string &id) {
  static const char *const types[] = {"talk", "fame", "character", "stealth"};
  int type = 0;
  while (type < IM_ARRAYSIZE(types) && id != types[type])
    type++;
  const auto state = HeroAbilities::GetState();
  if (type == IM_ARRAYSIZE(types) || !state.available)
    return;
  const auto names = EntryNames(HeroAbilities::expressions, HeroAbilities::numExpressions);
  ImGui::BeginDisabled(state.busy);
  for (int i = 0; i < HeroAbilities::numExpressions; i++) {
    if (expressionType[i] != type)
      continue;
    ImGui::PushID(i);
    EntryIcon(HeroAbilities::expressions[i].object);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(names[i].c_str());
    if (LearnMark(state.expression[i]))
      HeroAbilities::RequestExpression(i);
    ImGui::PopID();
  }
  ImGui::EndDisabled();
  Note(LevelText("expr_note"));
}

// the expression being set up, a place in HeroAbilities::expressions
int expression = ExpressionRule::first;

// the insults and the waves share their names
std::vector<std::string> ExpressionNames() {
  const std::vector<std::string> all = EntryNames(HeroAbilities::expressions, HeroAbilities::numExpressions);
  std::vector<std::string> names = all;
  for (size_t i = 0; i < all.size(); ++i) {
    int before = 0, after = 0;
    for (size_t j = 0; j < all.size(); ++j)
      if (all[j] == all[i])
        ++(j < i ? before : after);
    if (before + after > 1)
      names[i] += " " + std::to_string(before + 1);
  }
  return names;
}

void ExpressionPick() {
  const std::vector<std::string> names = ExpressionNames();
  // the changed ones are marked
  const auto label = [&](int i) { return ExpressionTuning::AnyChosen(i) ? names[i] + " *" : names[i]; };
  if (!ImGui::BeginCombo("##v", label(expression).c_str()))
    return;
  for (int i = ExpressionRule::first; i < HeroAbilities::numExpressions; ++i) {
    ImGui::PushID(i);
    if (ImGui::Selectable(label(i).c_str(), i == expression))
      expression = i;
    ImGui::PopID();
  }
  ImGui::EndCombo();
}

// the game's own, or what one of the places that fit gives
template <typename Fits, typename Set>
void ExpressionSource(int chosen, const char *noneLabel, Fits fits, Set set) {
  const std::vector<std::string> names = ExpressionNames();
  const std::string own = NewMenuText("NewMenu", "expr_own");
  const std::string preview = chosen == ExpressionRule::own ? own
      : chosen == ExpressionRule::none && noneLabel ? std::string(noneLabel) : names[chosen];
  if (!ImGui::BeginCombo("##v", preview.c_str()))
    return;
  if (ImGui::Selectable(own.c_str(), chosen == ExpressionRule::own))
    set(ExpressionRule::own);
  if (noneLabel && ImGui::Selectable(noneLabel, chosen == ExpressionRule::none))
    set(ExpressionRule::none);
  for (int i = ExpressionRule::first; i < HeroAbilities::numExpressions; ++i) {
    if (i == expression || !fits(i))
      continue;
    ImGui::PushID(i);
    if (ImGui::Selectable(names[i].c_str(), i == chosen))
      set(i);
    ImGui::PopID();
  }
  ImGui::EndCombo();
}

void ExpressionReaction() {
  const std::string none = NewMenuText("NewMenu", "expr_none");
  ExpressionSource(ExpressionTuning::Reaction(expression), none.c_str(), ExpressionTuning::Reacts,
                   [](int from) { ExpressionTuning::SetReaction(expression, from); });
}

void ExpressionGesture() {
  ImGui::BeginDisabled(!ExpressionTuning::Gestures(expression));
  ExpressionSource(ExpressionTuning::Gesture(expression), nullptr, ExpressionTuning::Gestures,
                   [](int from) { ExpressionTuning::SetGesture(expression, from); });
  ImGui::EndDisabled();
}

std::vector<std::string> AbilityNames() {
  const std::vector<std::string> all = EntryNames(HeroAbilities::abilities, HeroAbilities::numAbilities);
  std::vector<std::string> names;
  // the changed ones are marked
  for (const int i : Listing())
    names.push_back(AbilityTuning::AnyChosen(i) ? all[i] + " *" : all[i]);
  return names;
}

int ChosenAbility() {
  const std::vector<int> listed = Listing();
  const auto found = std::find(listed.begin(), listed.end(), tuned);
  return found == listed.end() ? 0 : static_cast<int>(found - listed.begin());
}

void ChooseAbility(int place) {
  const std::vector<int> listed = Listing();
  if (place >= 0 && place < static_cast<int>(listed.size()))
    tuned = listed[place];
}

void SummonWho() {
  // -1 lets the game choose the first creature of the spell
  int &creature = *(int *)(0x138306C);
  static SearchList list;
  const int picked = CreatureCombo("##v", creature, list,
      GetLang().ReadString("Abilities", "summon_game", "The game's choice"), "creatures", true);
  if (picked >= 0)
    creature = picked ? picked : -1;
}

void GhostWho() {
  static SearchList list;
  const int picked = CreatureCombo("##v", GhostCreatures::Chosen(), list,
      GetLang().ReadString("Abilities", "summon_swords", "Swords"), "creatures");
  if (picked >= 0) {
    GhostCreatures::Choose(picked);
    GhostCreatures::Save();
  }
}

void EffectSource() {
  const auto &none = GetLang().ReadString("Spell", "spell_fx_none", "Use an ability first");
  if (!ImGui::BeginCombo("##v", effect ? EffectName(effect).c_str() : none.c_str()))
    return;
  for (int i = 0; i < SpellEffects::RecentCount(); ++i) {
    const int recent = SpellEffects::Recent(i);
    if (!recent)
      continue;
    ImGui::PushID(i);
    if (ImGui::Selectable(EffectName(recent).c_str(), recent == effect))
      effect = recent;
    ImGui::PopID();
  }
  ImGui::EndCombo();
}

void EffectTarget() {
  static SearchList particles;
  ImGui::BeginDisabled(!effect);
  SearchPick pick;
  if (SearchCombo("##v", "", particles.Get([](SearchRows &rows) {
        for (int i = 0; i < NUM_PARTICLES; ++i)
          AddSearchRow(rows, i, szParticleList[i], szParticleList[i]);
      }), -1, pick, true, 0, "effects")) {
    if (CParticleEmitterDatabase *database = CParticleEmitterDatabase::Get()) {
      CCharString name((char *)pick.value.c_str());
      const int handle = database->GetEmitterTemplateHandleFromName(&name);
      swapsFull = handle > 0 && !SpellEffects::Swap(effect, handle);
      SaveEffectSwaps();
    }
  }
  ImGui::EndDisabled();
}

std::function<bool()> Patched(CodePatches::Id id) {
  return [id] { return CodePatches::Available(id); };
}

} // namespace

void RegisterHeroAbilities() {
  RegisterFunctions({
      FnBlock("~lvlhead", FnInGame, LevelHead),
      FnBlock("~lvl", FnInGame, Levels),
      FnBlock("~spells", FnInGame, Spells),
      FnBlock("~learn", FnInGame, Learn),
      FnBlock("~effects", FnInGame | FnDev, EffectSwaps),
      FnButton("learnall", flags,
               [] {
                 WorldActions::Queue([](CWorld *) {
                   CThing *hero = Game::Hero();
                   for (int i = 1; hero && i < MAX_NUMBER_OF_HERO_ABILITIES; i++)
                     hero->LearnAbility((EHeroAbility)i, 1, -1, 1);
                 });
               }),
      FnButton("maxall", flags,
               [] {
                 WorldActions::Queue([](CWorld *) {
                   CThing *hero = Game::Hero();
                   CTCInventoryAbilities *abilities =
                       hero ? (CTCInventoryAbilities *)hero->GetTC(TCI_HERO_ABILITIES) : nullptr;
                   if (abilities)
                     abilities->ForceAllAbilitesToMaxLevel();
                 });
               }),
      FnChoice("ability", flags, AbilityNames, ChosenAbility, ChooseAbility),
      When(Patched(CodePatches::KeepSummon),
           FnToggle("keepsummon", flags, [] { return keepSummonCreature; },
                    [](bool on) {
                      SetKeepSummonCreature(on);
                      RememberToggle(RT_KEEP_SUMMON_CREATURE, keepSummonCreature);
                    })),
      Picker("summonwho", flags, SummonWho),
      When(Patched(CodePatches::RushNoTarget),
           FnToggle("norush", flags, [] { return rushNoTarget; },
                    [](bool on) {
                      SetRushNoTarget(on);
                      RememberToggle(RT_RUSH_NO_TARGET, rushNoTarget);
                    })),
      Picker("ghostwho", flags, GhostWho),
      When(ShieldThorns::Available,
           FnToggle("thorns", flags, ShieldThorns::Enabled,
                    [](bool on) {
                      ShieldThorns::Set(on);
                      RememberToggle(RT_SHIELD_THORNS, ShieldThorns::Enabled());
                    })),
      When(ShieldThorns::Available,
           FnSlider("thornspct", flags, static_cast<float>(ShieldThornsRule::minPercent),
                    static_cast<float>(ShieldThornsRule::maxPercent), 10.0f,
                    [] { return static_cast<float>(SettingsMgr->iShieldThorns); },
                    [](float percent) {
                      SettingsMgr->iShieldThorns = ShieldThornsRule::Percent(static_cast<int>(percent + 0.5f));
                      SettingsMgr->SaveShieldThorns();
                    })),
      When(ShieldSound::Install,
           FnToggle("shieldmute", flags, [] { return SettingsMgr->bShieldMute; },
                    [](bool on) {
                      SettingsMgr->bShieldMute = on;
                      SettingsMgr->SaveShieldSound();
                    })),
      When(ShieldSound::Install, ShieldSoundFunction(flags)),
      When(ShieldSound::Install,
           FnSlider("shieldvol", flags, 0.0f, 100.0f, 5.0f,
                    [] { return static_cast<float>(SettingsMgr->iShieldVolume); },
                    [](float percent) {
                      SettingsMgr->iShieldVolume = ShieldSoundRule::Volume(static_cast<int>(percent + 0.5f));
                      SettingsMgr->SaveShieldSound();
                    })),
      When([] { return AbilityTuning::AnyChosen(tuned); },
           FnButton("abreset", flags, [] { AbilityTuning::Reset(tuned); })),
      When([] { return AbilityTuning::AnyChosen(-1); },
           FnButton("abresetall", flags | FnConfirm, [] { AbilityTuning::Reset(-1); })),

      Picker("fxsrc", FnInGame | FnDev, EffectSource),
      Picker("fxdst", FnInGame | FnDev, EffectTarget),
      FnButton("fxclear", FnInGame | FnDev, [] { SpellEffects::ClearRecent(); }),

      FnBlock("~expr", FnInGame, Expressions),
      When(ExpressionTuning::Ready, Picker("exsel", FnInGame, ExpressionPick)),
      When(ExpressionTuning::Ready, Picker("exreact", FnInGame, ExpressionReaction)),
      When(ExpressionTuning::Ready, Picker("exgest", FnInGame, ExpressionGesture)),
      When([] { return ExpressionTuning::AnyChosen(expression); },
           FnButton("exreset", flags, [] { ExpressionTuning::Reset(expression); })),
      When([] { return ExpressionTuning::AnyChosen(-1); },
           FnButton("exresetall", flags | FnConfirm, [] { ExpressionTuning::Reset(-1); })),

      FnButton("learnexp", flags,
               [] {
                 WorldActions::Queue([](CWorld *) {
                   CThing *hero = Game::Hero();
                   for (auto expression : expressionNames) {
                     if (!hero)
                       break;
                     CCharString name((char *)expression);
                     hero->LearnExpression(&name, -1, 1);
                   }
                 });
               }),
  });
}

void StopSoundPreview() {
  if (!previewed.empty())
    Preview(std::string());
}
