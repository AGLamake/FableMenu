#include "Sections.h"
#include "HeroCommon.h"
#include "../Strings.h"
#include "../../CodePatches.h"
#include "../../CharacterAppearance.h"
#include "../../HeroHands.h"
#include "../../HeroSize.h"
#include "../../menu/HeroParts.h"

// Looks of the hero, and the debug tab

namespace {

const unsigned flags = FnInGame | FnPinnable;

// the game's own values are unknown, so the last chosen ones are kept
int alpha = 255;
float color[3] = {1.0f, 1.0f, 1.0f};
bool highlight = false;
float highlightColor[3] = {1.0f, 1.0f, 1.0f};
float innerRadius = 1.0f;
float outerRadius = 10.0f;
float lightColor[3] = {1.0f, 1.0f, 1.0f};

int modeID = 0;
bool aggressive = false;
AnimationOptions animation = {"ST_SNEAK"};
bool destroyDropped = false;
std::string character = "CREATURE_HERO";
bool characterInvalid = false;
bool uninit = true;

// The model is rebuilt a few times a second while a slider of the morph moves
bool morphChanged = false;

void ApplyMorph() {
  static DWORD appliedAt = 0;
  CTCHeroMorph *morph = HeroTC<CTCHeroMorph>(TCI_APPEARANCE_MORPH);
  if (!morphChanged || !morph || GetTickCount() - appliedAt < 200)
    return;
  morph->m_bUpdate = true;
  morphChanged = false;
  appliedAt = GetTickCount();
}

MenuFunction Morph(const char *id, float CTCHeroMorph::*member) {
  return When(Has(TCI_APPEARANCE_MORPH),
              FnSlider(id, flags, 0.0f, 1.0f, 0.01f,
                       [member] {
                         // the row is drawn each frame, so the last step of a drag gets in
                         ApplyMorph();
                         return HeroTC<CTCHeroMorph>(TCI_APPEARANCE_MORPH)->*member;
                       },
                       [member](float value) {
                         if (CTCHeroMorph *morph = HeroTC<CTCHeroMorph>(TCI_APPEARANCE_MORPH)) {
                           morph->*member = value;
                           morphChanged = true;
                         }
                       }));
}

void Paint() {
  CRGBAFloat tint(color[0], color[1], color[2], 1.0f);
  QueueOnTC<CTCGraphicAppearance>(Game::Hero(), TCI_GRAPHIC_APPEARANCE_NEW,
                                  [tint, value = alpha](CTCGraphicAppearance *look) mutable {
                                    look->SetAlpha(value);
                                    look->SetColor(&tint.GetUINTColor(), look);
                                  });
}

void Highlight() {
  CRGBAFloat shine(highlightColor[0], highlightColor[1], highlightColor[2], 1.0f);
  QueueOnTC<CTCGraphicAppearance>(Game::Hero(), TCI_GRAPHIC_APPEARANCE_NEW,
                                  [shine, on = highlight](CTCGraphicAppearance *look) mutable {
                                    if (on)
                                      look->SetAsHighlighted(5, 0, &shine.GetUINTColor(), 1, 1,
                                                             MESH_EFFECT_PRIORITY_SHIELD_SPELL_SPECIAL_OVERRIDE, look);
                                    else
                                      look->ClearHighlighted(look);
                                  });
}

std::function<void(float *)> ReadColor(const float *value) {
  return [value](float *out) { memcpy(out, value, 3 * sizeof(float)); };
}

CTCLight *Light() { return HeroTC<CTCLight>(TCI_LIGHT); }

MenuFunction Radius(const char *id, float *radius, bool inner) {
  return When(Has(TCI_LIGHT), FnNumber(id, flags, 0.0f, 1000.0f, 0.5f, [radius] { return *radius; },
                                       [radius, inner](float value) {
                                         *radius = value;
                                         QueueOnTC<CTCLight>(Game::Hero(), TCI_LIGHT,
                                                             [value, inner](CTCLight *light) {
                                                               if (inner)
                                                                 light->SetInnerRadius(value);
                                                               else
                                                                 light->SetOuterRadius(value);
                                                             });
                                       }));
}

// The sizes are kept between launches
MenuFunction Size(const char *id, float (*get)(), void (*set)(float)) {
  return When([] { return HeroSize::Available(); },
              FnNumber(id, flags, HeroSize::minSize, HeroSize::maxSize, 0.1f, get, [set](float size) {
                set(size);
                HeroSize::Save();
              }));
}

void Hair() {
  if (CThing *hero = Game::Hero())
    DrawHeroHair(hero, "##v");
}

void Tattoo() {
  const auto state = HeroTattoos::GetState();
  if (state.available)
    DrawTattooPicker(state, "##v");
}

void WornTattoos(const std::string &) {
  const auto state = HeroTattoos::GetState();
  if (!state.available)
    return;
  DrawWornTattoos(state, false);
  DrawFunction("tatoff");
}

void Weapon(int kind) {
  if (CThing *hero = Game::Hero())
    DrawWeaponModels(hero, true, kind, "##v");
}

void BodyModel() {
  if (CThing *hero = Game::Hero())
    DrawCharacterModels(hero, true, "##v");
}

void Eyes() {
  if (CThing *hero = Game::Hero())
    DrawEyeModels(hero, true, "##v");
}

void Modes() {
  CPlayer *player = Game::MainPlayer();
  if (!player)
    return;
  static SearchList modes;
  const Translation *mode = getById(player_modes_dir, modeID);
  SearchPick pick;
  if (SearchCombo("##v", mode ? mode->translate : "",
                  modes.Get([](SearchRows &rows) { AddSearchRows(rows, player_modes_dir); }), modeID, pick))
    modeID = pick.id;

  // the modes the player is in now, the game's own list read in place
  std::vector<EPlayerMode> current;
  if (auto *head = player->m_lPlayerModes.head) {
    auto *node = head->next;
    for (int count = 0; node && node != head && count < 64; ++count, node = node->next)
      current.push_back(node->value);
  }
  for (int i = 0; i < (int)current.size(); i++) {
    const EPlayerMode each = current[i];
    ImGui::PushID(i);
    // a mode the menu does not know keeps its number
    std::string name = std::to_string((int)each);
    if ((unsigned)each < NUM_PLAYER_MODE_NAMES)
      name = findValue(player_modes_dir, szPlayerModeNames[each]).second.translate;
    ImGui::BulletText("%s", name.c_str());
    if (current.size() > 1) {
      ImGui::SameLine();
      if (ImGui::SmallButton(GetLang().ReadString("Player", "player_button_remove", "Remove").c_str()))
        WorldActions::Queue([each](CWorld *) {
          if (CPlayer *player = Game::MainPlayer())
            player->RemoveMode(each);
        });
    }
    ImGui::PopID();
  }
}

void Animation() {
  static SearchList animations;
  SearchPick pick;
  if (SearchCombo("##v", ListName(creature_animations_dir, animation.name),
                  animations.Get([](SearchRows &rows) { AddSearchRows(rows, creature_animations_dir); }),
                  -1, pick, true))
    animation.name = pick.value;
}

void Character() {
  static const char *const definitions[] = {"CREATURE_HERO", "CREATURE_HERO_BALVERINE", "CREATURE_HERO_TRAINING",
                                            "CREATURE_HERO_CHILD"};
  SearchPick pick;
  if (SearchCombo("##v", ListName(crt_dir, character), [](SearchRows &rows) {
        for (const char *definition : definitions)
          AddSearchRow(rows, 0, ListName(crt_dir, definition), definition);
      }, -1, pick, true))
    character = pick.value;
  if (characterInvalid)
    ImGui::TextColored(ImVec4(1.f, 0.3f, 0.3f, 1.f), "%s",
        GetLang().ReadString("Player", "player_invalid_character", "Invalid character definition").c_str());
}

void RespawnPosition() {
  CVector *position = FGlobals::GOverridePlayerStartPos;
  ImGui::InputFloat3("##v", &position->X, "%.1f");
  CThing *hero = Game::Hero();
  if (ImGui::Button(GetLang().ReadString("Player", "player_get_position", "Get Player Position").c_str()) && hero)
    ReadPosition(hero, *position);
}

void Respawn() {
  characterInvalid = DefIndex(character.c_str()) <= 0;
  if (!characterInvalid)
    RespawnHero(character, uninit);
}

std::function<bool()> Patched(CodePatches::Id id) {
  return [id] { return CodePatches::Available(id); };
}

} // namespace

void RegisterHeroLooks() {
  RegisterFunctions({
      Morph("mstr", &CTCHeroMorph::m_fStrength),
      Morph("mfat", &CTCHeroMorph::m_fFat),
      Morph("mskl", &CTCHeroMorph::m_fSkill),
      Morph("mage", &CTCHeroMorph::m_fAge),
      Morph("malign", &CTCHeroMorph::m_fAlign),
      Morph("mwill", &CTCHeroMorph::m_fWill),
      Morph("mbers", &CTCHeroMorph::m_fBerserk),
      When(Has(TCI_APPEARANCE_MORPH),
           FnToggle("mkid", flags, [] { return HeroTC<CTCHeroMorph>(TCI_APPEARANCE_MORPH)->m_bKid; },
                    [](bool on) {
                      if (CTCHeroMorph *morph = HeroTC<CTCHeroMorph>(TCI_APPEARANCE_MORPH)) {
                        morph->m_bKid = on;
                        morph->m_bUpdate = true;
                      }
                    })),

      When(Has(TCI_HERO_ATTACHABLE_APPEARANCE_MODIFIERS), Picker("hair", flags, Hair)),
      Picker("tattoo", flags, Tattoo),
      FnBlock("~tattoos", FnInGame, WornTattoos),
      When(
          [] {
            const auto state = HeroTattoos::GetState();
            return state.available && !state.busy && (!state.worn.empty() || state.unknown);
          },
          FnButton("tatoff", flags | FnConfirm, [] { HeroTattoos::RequestRemoveAll(); })),

      FnToggle("hidesheath", flags, [] { return hideSheathedWeapons.load(); },
               [](bool on) {
                 ApplyToggle(RT_HIDE_SHEATHED, on, nullptr);
                 RememberToggle(RT_HIDE_SHEATHED, hideSheathedWeapons.load());
               }),
      Picker("meleelook", flags, [] { Weapon(meleeOnly); }),
      Picker("rangedlook", flags, [] { Weapon(rangedOnly); }),
      Picker("lefthand", FnInGame | FnDev, [] { DrawHeroHandItem("##v"); }),

      Size("scale", HeroSize::Hero, HeroSize::SetHero),
      Size("wsize", HeroSize::Weapon, HeroSize::SetWeapon),
      When(Has(TCI_GRAPHIC_APPEARANCE_NEW), FnSlider("alpha", flags, 0.0f, 255.0f, 1.0f, [] { return (float)alpha; },
                                                     [](float value) {
                                                       alpha = (int)value;
                                                       Paint();
                                                     })),
      When(Has(TCI_GRAPHIC_APPEARANCE_NEW), FnColor("hcolor", flags, ReadColor(color),
                                                    [](const float *chosen) {
                                                      memcpy(color, chosen, sizeof(color));
                                                      Paint();
                                                    })),
      When(Has(TCI_GRAPHIC_APPEARANCE_NEW), FnToggle("hion", flags, [] { return highlight; },
                                                     [](bool on) {
                                                       highlight = on;
                                                       Highlight();
                                                     })),
      When(Has(TCI_GRAPHIC_APPEARANCE_NEW), FnColor("hlcolor", flags, ReadColor(highlightColor),
                                                    [](const float *chosen) {
                                                      memcpy(highlightColor, chosen, sizeof(highlightColor));
                                                      if (highlight)
                                                        Highlight();
                                                    })),
      When(Has(TCI_GRAPHIC_APPEARANCE_NEW), FnButton("hloff", flags,
                                                     [] {
                                                       highlight = false;
                                                       Highlight();
                                                     })),

      When(Has(TCI_LIGHT), FnToggle("lon", flags, [] { return Light()->m_bActive; },
                                    [](bool on) {
                                      QueueOnTC<CTCLight>(Game::Hero(), TCI_LIGHT, [on](CTCLight *light) {
                                        light->m_bActive = on;
                                        light->SetOverridden(1);
                                        light->SetActive(on);
                                      });
                                    })),
      When(Has(TCI_LIGHT), FnColor("lcolor", flags, ReadColor(lightColor),
                                   [](const float *chosen) {
                                     memcpy(lightColor, chosen, sizeof(lightColor));
                                     CRGBAFloat tint(chosen[0], chosen[1], chosen[2], 1.0f);
                                     QueueOnTC<CTCLight>(Game::Hero(), TCI_LIGHT, [tint](CTCLight *light) mutable {
                                       light->SetColour(&tint.GetUINTColor());
                                     });
                                   })),
      Radius("lin", &innerRadius, true),
      Radius("lout", &outerRadius, false),

      Picker("bodymodel", flags, BodyModel),
      Picker("eyes", FnInGame | FnDev, Eyes),

      Picker("pmode", flags, Modes),
      FnButton("pmodeadd", flags,
               [] {
                 WorldActions::Queue([mode = (EPlayerMode)modeID](CWorld *) {
                   if (CPlayer *player = Game::MainPlayer())
                     player->AddMode(mode, 0);
                 });
               }),
      FnToggle("aggr", flags, [] { return aggressive; },
               [](bool on) {
                 aggressive = on;
                 WorldActions::Queue([on](CWorld *) {
                   CPlayer *player = Game::MainPlayer();
                   if (!player)
                     return;
                   if (!FGlobals::GUsePassiveAggressiveMode)
                     FGlobals::GUsePassiveAggressiveMode = 1;
                   player->SetAgressiveMode(on);
                 });
               }),

      Picker("anim", flags, Animation),
      Option("aloop", flags, &animation.looping),
      Option("aphys", flags, &animation.usePhysics),
      Option("amove", flags, &animation.useMovement),
      Option("alook", flags, &animation.allowLooking),
      Option("alast", flags, &animation.stayOnLastFrame),
      Option("await", flags, &animation.wait),
      FnNumber("aprio", flags, 0.0f, 100.0f, 1.0f, [] { return (float)animation.priority; },
               [](float value) { animation.priority = (int)value; }),
      FnNumber("anum", flags, 0.0f, 1000.0f, 1.0f, [] { return (float)animation.loops; },
               [](float value) { animation.loops = (int)value; }),
      FnButton("aplay", flags,
               [] {
                 if (CThing *hero = Game::Hero())
                   PlayAnimation(hero, animation);
               }),

      FnButton("crate", flags,
               [] {
                 if (CThing *hero = Game::Hero())
                   GetMenu().TakeActionItem(hero, (char *)"OBJECT_CRATE_SMALL_EXPLOSIVE_01_USABLE");
               }),
      When(Patched(CodePatches::DropSheathed),
           FnButton("dropit", flags,
                    [] {
                      if (CThing *hero = Game::Hero())
                        DropCarried(hero, destroyDropped);
                    })),
      FnButton("finish", flags,
               [] {
                 WorldActions::QueueOnThing(Game::Hero(),
                                            [](CWorld *, CThing *hero) { hero->FinishCurrentAction(); });
               }),
      Option("destroydrop", flags, &destroyDropped),

      Picker("chardef", flags, Character),
      Option("reinit", flags, &uninit),
      Picker("resppos", flags, RespawnPosition),
      When(Patched(CodePatches::ReinitCharacter), FnButton("resp", flags | FnConfirm, Respawn)),
  });
}
