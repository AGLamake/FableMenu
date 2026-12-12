#include "Sections.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Theme.h"
#include "../../AbilityTuning.h"
#include "../../CodePatches.h"
#include "../../GhostCreatures.h"
#include "../../SpellEffects.h"
#include "../../menu/HeroParts.h"

// Abilities and expressions of the hero

namespace {

const unsigned flags = FnInGame | FnPinnable;

// the ability whose strength is shown
int tuned = 0;
// the effect picked to be swapped, and whether there was no room for it
int effect = 0;
bool swapsFull = false;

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

// The options that belong to one ability
void OwnOptions() {
  if (tuned == HeroAbilities::summonSpell) {
    DrawFunction("summonwho");
    DrawFunction("keepsummon");
  }
  if (tuned == HeroAbilities::assassinRush)
    DrawFunction("norush");
  if (tuned == HeroAbilities::ghostSword && AbilityTuning::CanSummon())
    DrawFunction("ghostwho");
}

void Strength() {
  // show the ability an option asked for belongs to
  if (NewMenu::Flashing("summonwho") || NewMenu::Flashing("keepsummon"))
    tuned = HeroAbilities::summonSpell;
  if (NewMenu::Flashing("norush"))
    tuned = HeroAbilities::assassinRush;
  if (NewMenu::Flashing("ghostwho"))
    tuned = HeroAbilities::ghostSword;

  Heading(GetLang().ReadString("Abilities", "title", "Ability strength"));
  if (AbilityTuning::Failed()) {
    Note(Unavailable());
    DrawFunction("summonwho");
    DrawFunction("keepsummon");
    return;
  }
  if (!AbilityTuning::Ready())
    return;
  Note(GetLang().ReadString("Abilities", "help",
      "Counts from the next use of the ability, for enemies who use it too. Remembered after a restart. Ctrl+click a slider to type any number: very large ones can hang or crash the game."));
  DrawFunction("ability");
  DrawAbilityTable(tuned);
  OwnOptions();
  DrawFunction("abreset");
}

void Effects() {
  Heading(GetLang().ReadString("Spell", "spell_fx_text", "Ability effects (experimental)"));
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

void Abilities(const std::string &) {
  if (!Game::Hero())
    return;
  DrawFunction("learnall");
  DrawFunction("maxall");
  DrawFunction("abresetall");
  const auto state = HeroAbilities::GetState();
  if (state.available) {
    ImGui::Spacing();
    Note(GetLang().ReadString("Exp", "exp_abilities_help",
        "Checked abilities are learned. Unchecking removes the ability the way quests in the game take it away. - and + change the level without spending experience."));
    ImGui::BeginDisabled(state.busy);
    DrawAbilityChecks(state);
    ImGui::EndDisabled();
  }
  Strength();
  if (DeveloperMode())
    Effects();
}

void Expressions(const std::string &) {
  DrawFunction("learnexp");
  const auto state = HeroAbilities::GetState();
  if (!state.available)
    return;
  Note(GetLang().ReadString("Exp", "exp_expressions_help",
      "Checked expressions are learned. The game can't forget an expression, so they can only be added."));
  ImGui::BeginDisabled(state.busy);
  DrawExpressionChecks(state);
  ImGui::EndDisabled();
}

std::vector<std::string> AbilityNames() {
  std::vector<std::string> names = EntryNames(HeroAbilities::abilities, HeroAbilities::numAbilities);
  // the changed ones are marked
  for (int i = 0; i < (int)names.size(); i++)
    if (AbilityTuning::AnyChosen(i))
      names[i] += " *";
  return names;
}

void SummonWho() {
  // -1 lets the game choose the first creature of the spell
  int &creature = *(int *)(0x138306C);
  static SearchList list;
  const int picked = CreatureCombo("##v", creature, list,
      GetLang().ReadString("Abilities", "summon_game", "The game's choice"));
  if (picked >= 0)
    creature = picked ? picked : -1;
}

void GhostWho() {
  static SearchList list;
  const int picked = CreatureCombo("##v", GhostCreatures::Chosen(), list,
      GetLang().ReadString("Abilities", "summon_swords", "Swords"));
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
      }), -1, pick, true)) {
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
      FnBlock("~abil", FnInGame, Abilities),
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
      FnChoice("ability", flags, AbilityNames, [] { return tuned; }, [](int ability) { tuned = ability; }),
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
      When([] { return AbilityTuning::AnyChosen(tuned); },
           FnButton("abreset", flags, [] { AbilityTuning::Reset(tuned); })),
      When([] { return AbilityTuning::AnyChosen(-1); },
           FnButton("abresetall", flags | FnConfirm, [] { AbilityTuning::Reset(-1); })),

      Picker("fxsrc", FnInGame | FnDev, EffectSource),
      Picker("fxdst", FnInGame | FnDev, EffectTarget),
      FnButton("fxclear", FnInGame | FnDev, [] { SpellEffects::ClearRecent(); }),

      FnBlock("~expr", FnInGame, Expressions),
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
