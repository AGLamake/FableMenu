#include "MenuCommon.h"
#include "ThingActions.h"
#include "HeroParts.h"
#include "SearchList.h"
#include "../ui/Rows.h"
#include "../../fable/GameAccess.h"
#include "../DefTable.h"
#include "../NpcWeapons.h"
#include "../Bodyguards.h"
#include "../Possession.h"
#include "../DeathExperience.h"
#include "../HeroHands.h"
#include "../MapMarks.h"
#include "../WifeDowry.h"
#include "../ThingTransform.h"
#include "../ThingText.h"
#include "../../gui/imgui/imgui_internal.h"

struct OpinionDeed {
  EOpinionDeedType type;
  const char *key;
  const char *name;
};

// no crimes here: they bring guards and fines
static const OpinionDeed opinionDeeds[] = {
    {OPINION_DEED_TYPE_RECEIVE_GIFT_FRIENDLY, "deed_gift_friendly", "Friendly Gift"},
    {OPINION_DEED_TYPE_RECEIVE_GIFT_ROMANTIC, "deed_gift_romantic", "Romantic Gift"},
    {OPINION_DEED_TYPE_RECEIVE_GIFT_OFFENSIVE, "deed_gift_offensive", "Offensive Gift"},
    {OPINION_DEED_TYPE_SCRIPT_ACTION_NICE_SMALL, "deed_nice_small", "Small Kindness"},
    {OPINION_DEED_TYPE_SCRIPT_ACTION_NICE_LARGE, "deed_nice_large", "Big Kindness"},
    {OPINION_DEED_TYPE_SCRIPT_ACTION_ANNOYING_SMALL, "deed_annoying_small", "Small Annoyance"},
    {OPINION_DEED_TYPE_SCRIPT_ACTION_ANNOYING_LARGE, "deed_annoying_large", "Big Annoyance"},
    {OPINION_DEED_TYPE_EXPRESSION_THANKS, "deed_thanks", "Thanks"},
    {OPINION_DEED_TYPE_EXPRESSION_APOLOGY_NO_CRIME, "deed_apology", "Apology"},
    {OPINION_DEED_TYPE_EXPRESSION_FLIRT, "deed_flirt", "Flirt"},
    {OPINION_DEED_TYPE_EXPRESSION_HEROIC_STANCE, "deed_heroic_stance", "Heroic Stance"},
    {OPINION_DEED_TYPE_EXPRESSION_SNEER, "deed_sneer", "Sneer"},
    {OPINION_DEED_TYPE_EXPRESSION_MIDDLE_FINGER, "deed_middle_finger", "Middle Finger"},
    {OPINION_DEED_TYPE_EXPRESSION_THREATEN_SMALL, "deed_threaten_small", "Threaten"},
    {OPINION_DEED_TYPE_EXPRESSION_THREATEN_LARGE, "deed_threaten_large", "Threaten Hard"},
};

static const char *const attitudeKeys[OPINION_ATTITUDE_TYPE_LAST][2] = {
    {"att_none", "None"},
    {"att_respect", "Respect"},
    {"att_awe", "Awe"},
    {"att_disdain", "Disdain"},
    {"att_fear", "Fear"},
    {"att_friendliness", "Friendliness"},
    {"att_worship", "Worship"},
    {"att_ridiculous", "Ridicule"},
    {"att_offensive", "Offended"},
    {"att_agreeable", "Agreeable"},
    {"att_ugly", "Finds Ugly"},
    {"att_attracted", "Attracted"},
    {"att_love", "Love"},
    {"att_wife_love", "Wife: Love"},
    {"att_wife_like", "Wife: Like"},
    {"att_wife_neutral", "Wife: Neutral"},
    {"att_wife_dislike", "Wife: Dislike"},
    {"att_wife_hate", "Wife: Hate"},
};

static void DrawDeathExperience(CThing *creature) {
  CPlayer *plr = Game::MainPlayer();
  if (!plr || creature == plr->GetCharacterThing() || !DeathExperience::Supported())
    return;
  int amount = DeathExperience::Amount(creature);
  ImGui::PushItemWidth(ImGui::GetFontSize() * 9.0f);
  if (ImGui::InputInt(GetLang().ReadString("CrtData", "cd_death_xp", "Experience left on death").c_str(), &amount, 100, 1000))
    DeathExperience::Set(creature, (std::max)(0, (std::min)(amount, 1000000)));
  ImGui::PopItemWidth();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_death_xp_help",
      "Experience orbs the hero gets for killing this creature; 0 - none. Until changed, it is the value of its kind, to which bonuses of the hero are added; your number is given exactly. Forgotten when the area is loaded again.").c_str());
}

void FableMenu::DrawOpinionCollapse(CThing *creature) {
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  CPlayer *plr = Game::MainPlayer();
  CThing *hero = plr ? plr->GetCharacterThing() : nullptr;
  if (!script || !hero || creature == hero)
    return;

  if (!creature->HasTC(TCI_CREATURE_OPINION_OF_HERO)) {
    ImGui::TextWrapped("%s", GetLang()
                           .ReadString("Opinion", "op_no_opinion",
                                       "This creature has no opinion of the hero.")
                           .c_str());
    return;
  }

  int attitude = script->EntityGetOpinionAttitudeToPlayer(creature);
  if (attitude < 0 || attitude >= OPINION_ATTITUDE_TYPE_LAST)
    attitude = OPINION_ATTITUDE_TYPE_NONE;
  ImGui::Text("%s: %s",
              GetLang().ReadString("Opinion", "op_attitude", "Attitude").c_str(),
              GetLang()
                  .ReadString("Opinion", attitudeKeys[attitude][0],
                              attitudeKeys[attitude][1])
                  .c_str());
  if (DeveloperMode()) {
    // the game shares these strings from a static table, nothing to free
    CCharString attitudeName;
    script->EntityGetOpinionAttitudeToPlayerAsString(creature, &attitudeName);
    if (attitudeName.unk) {
      ImGui::SameLine();
      ImGui::TextDisabled("(%s)", attitudeName.GetStringData());
    }
  }

  static const char *const opinionKeys[OPINION_LAST][2] = {
      {"op_morality", "Morality"},
      {"op_renown", "Renown"},
      {"op_scariness", "Scariness"},
      {"op_agreeableness", "Agreeableness"},
      {"op_attractiveness", "Attractiveness"},
  };
  for (int i = 0; i < OPINION_LAST; i++) {
    ImGui::Text("%s: %.2f",
                GetLang()
                    .ReadString("Opinion", opinionKeys[i][0], opinionKeys[i][1])
                    .c_str(),
                script->EntityGetOpinionOfPlayer(creature, (EOpinion)i));
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Opinion", "op_values_help",
      "How this character sees the hero. The game turns these values into the attitude above.").c_str());

  ImGui::Separator();
  static int deedIndex = 0;
  ImGui::PushItemWidth(-FLT_MIN);
  SearchPick pick;
  if (SearchCombo("##deed", GetLang().ReadString("Opinion", opinionDeeds[deedIndex].key, opinionDeeds[deedIndex].name),
                  [](SearchRows &rows) {
                    for (int i = 0; i < IM_ARRAYSIZE(opinionDeeds); ++i)
                      AddSearchRow(rows, i, GetLang().ReadString("Opinion", opinionDeeds[i].key, opinionDeeds[i].name));
                  }, deedIndex, pick))
    deedIndex = pick.id;
  ImGui::PopItemWidth();
  if (ImGui::Button(GetLang()
                        .ReadString("Opinion", "op_do_deed", "Do Deed")
                        .c_str())) {
    ThingActions::DoDeed(creature, deedIndex);
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Opinion", "op_deed_help",
      "The hero does the chosen deed to this character as if it really happened, and their opinion changes the way the game decides.").c_str());
}

void FableMenu::DrawAppearanceCollapse(CThing *thing) {
  static int alpha = 255;
  ImGui::SliderInt(
      GetLang().ReadString("Appearance", "ap_alpha", "Alpha").c_str(), &alpha,
      0, 255);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Appearance", "ap_alpha_help",
      "Controls visibility: 0 is transparent and 255 is opaque. Press Update to apply appearance changes.").c_str());

  static ImVec4 appearanceColor = {1.0, 1.0, 1.0, 1.0};
  ImGui::ColorEdit3(
      GetLang().ReadString("Appearance", "ap_color", "Color").c_str(),
      (float *)&appearanceColor);

  static bool highlight = false;
  static ImVec4 highlightColor = {1.0, 1.0, 1.0, 1.0};

  ImGui::Checkbox(
      GetLang()
          .ReadString("Appearance", "ap_change_highlight", "Change Highlight")
          .c_str(),
      &highlight);

  if (highlight) {
    ImGui::ColorEdit4(
        GetLang().ReadString("Appearance", "ap_highlight", "Highlight").c_str(),
        (float *)&highlightColor);
  }

  static float scale = 1.0f;

  ImGui::InputFloat(
      GetLang().ReadString("Appearance", "ap_scale", "Scale").c_str(), &scale);

  if (ImGui::Button(
          GetLang()
              .ReadString("Appearance", "ap_btn_update", "Update##Appearance")
              .c_str(),
          {-FLT_MIN, 0})) {
    ThingActions::Look look;
    look.alpha = alpha;
    look.scale = scale;
    look.highlight = highlight;
    memcpy(look.colour, &appearanceColor, sizeof(look.colour));
    memcpy(look.highlightColour, &highlightColor, sizeof(look.highlightColour));
    ThingActions::ApplyLook(thing, look);
  }

  if (ImGui::Button(GetLang()
                        .ReadString("Appearance", "ap_btn_clear_highlight",
                                    "Clear Highlight")
                        .c_str(),
                    {-FLT_MIN, 0})) {
    QueueOnTC<CTCGraphicAppearance>(thing, TCI_GRAPHIC_APPEARANCE_NEW,
                                    [](CTCGraphicAppearance *ga) { ga->ClearHighlighted(ga); });
  }

  CTCLight *light = (CTCLight *)thing->GetTC(TCI_LIGHT);

  if (light) {
    ImGui::Separator();
    ImGui::Text(
        "%s", GetLang().ReadString("Appearance", "ap_light", "Light").c_str());
    ImGui::Separator();
    static float lightFlicker = 1.0f;
    static float innerRadius = 1.0f;
    static float outerRadius = 10.0f;
    static ImVec4 lightColor = {1.0, 1.0, 1.0, 1.0};

    if (ImGui::InputFloat(
            GetLang()
                .ReadString("Appearance", "ap_inner_radius", "Inner Radius")
                .c_str(),
            &innerRadius)) {
      QueueOnTC<CTCLight>(thing, TCI_LIGHT,
                          [radius = innerRadius](CTCLight *light) { light->SetInnerRadius(radius); });
    }
    if (ImGui::InputFloat(
            GetLang()
                .ReadString("Appearance", "ap_outer_radius", "Outer Radius")
                .c_str(),
            &outerRadius)) {
      QueueOnTC<CTCLight>(thing, TCI_LIGHT,
                          [radius = outerRadius](CTCLight *light) { light->SetOuterRadius(radius); });
    }
    if (ImGui::ColorEdit3(
            GetLang()
                .ReadString("Appearance", "ap_light_color", "Light Color")
                .c_str(),
            (float *)&lightColor)) {
      CRGBAFloat lcolor = {lightColor.x, lightColor.y, lightColor.z,
                           lightColor.w};
      QueueOnTC<CTCLight>(thing, TCI_LIGHT, [lcolor](CTCLight *light) mutable {
        light->SetColour(&lcolor.GetUINTColor());
      });
    }
    bool lightActive = light->m_bActive;
    if (ImGui::Checkbox(
            GetLang()
                .ReadString("Appearance", "ap_enable_light", "Enable Light")
                .c_str(),
            &lightActive)) {
      QueueOnTC<CTCLight>(thing, TCI_LIGHT, [lightActive](CTCLight *light) {
        light->m_bActive = lightActive;
        light->SetOverridden(1);
        light->SetActive(lightActive);
      });
    }
  }
}

void DrawAnimationCollapse(CThing *thing) {
  static std::string animationName = "ST_SNEAK";
  static bool stayOnLastFrame;
  static bool useMovement;
  static bool addAsQueuedAction;
  static bool waitForAnimToFinish;
  static bool usePhysics;
  static bool allowLooking;
  static bool looping;
  static int numLoops;
  static int animPriority;

  ImGui::Separator();
  ImGui::Text(
      "%s", GetLang().ReadString("Animation", "anim_text", "Animations").c_str());
  ImGui::Separator();
  static SearchList animations;
  SearchPick pick;
  if (SearchCombo("##animations", ListName(creature_animations_dir, animationName),
                  animations.Get([](SearchRows &rows) { AddSearchRows(rows, creature_animations_dir); }),
                  -1, pick, true))
    animationName = pick.value;
  ImGui::SameLine();
  ImGui::Text(
      "%s", GetLang().ReadString("Animation", "anim_name", "Animation Name").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Animation", "anim_options_help",
      "Select an animation or enter its internal name. Looping repeats it; movement and physics options control how it plays. Priority affects action ordering. An unsuitable animation may interrupt behavior.").c_str());
  ImGui::Checkbox(
      GetLang().ReadString("Animation", "anim_looping", "Looping").c_str(),
      &looping);
  ImGui::SameLine();
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_use_physics", "Use Physics")
          .c_str(),
      &usePhysics);
  ImGui::SameLine();
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_use_movement", "Use Movement")
          .c_str(),
      &useMovement);
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_allow_looking", "Allow Looking")
          .c_str(),
      &allowLooking);
  ImGui::SameLine();
  ImGui::Checkbox(
      GetLang()
          .ReadString("Animation", "anim_stay_last_frame", "Stay In Last Frame")
          .c_str(),
      &stayOnLastFrame);
  ImGui::SameLine();
  ImGui::Checkbox(GetLang()
                      .ReadString("Animation", "anim_wait_finish",
                                  "Wait For Anim To Finish")
                      .c_str(),
                  &waitForAnimToFinish);
  ImGui::Separator();
  LimitedInt(
      GetLang()
          .ReadString("Animation", "anim_priority", "Animation Priority")
          .c_str(),
      &animPriority, 0, 100);
  if (looping)
    LimitedInt(
        GetLang()
            .ReadString("Animation", "anim_num_loops", "Number Loops")
            .c_str(),
        &numLoops, 0, 1000);
  if (ImGui::Button(
          GetLang()
              .ReadString("Animation", "anim_btn_play", "Play Animation")
              .c_str(),
          {-FLT_MIN, 0})) {
    if (!thing->HasTC(TCI_SCRIPTED_CONTROL))
      return;

    PlayAnimation(thing, {animationName, stayOnLastFrame, looping, numLoops, useMovement, animPriority,
                          waitForAnimToFinish, usePhysics, allowLooking});
  }
}

void PlayAnimation(CThing *thing, const AnimationOptions &options) {
  if (!thing->HasTC(TCI_SCRIPTED_CONTROL))
    return;

  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification("%s", options.name.c_str());
  QueueOnTC<CTCScriptedControl>(
      thing, TCI_SCRIPTED_CONTROL, [options](CTCScriptedControl *scriptControl) {
        CTCScriptedControl::CActionBase *animation =
            (CTCScriptedControl::CActionBase *)GameMalloc(GameSize::PlayAnimation);
        if (!animation)
          return;
        CCharString name((char *)options.name.c_str());
        new (animation) CActionPlayAnimation(
            animation, &name, options.stayOnLastFrame, options.looping, options.loops, options.useMovement,
            options.priority, 0, options.wait, options.usePhysics, false, options.allowLooking);
        scriptControl->AddAction(animation);
      });
}

// The weapon leaves the hand a while after the action starts, so the patch stays
// for this many world updates and is then taken back
static int dropUpdates = 0;

void UpdateDropPatch() {
  if (dropUpdates > 0 && --dropUpdates == 0)
    CodePatches::Set(CodePatches::DropSheathed, false);
}

void DropCarried(CThing *thing, bool destroyDropped) {
    WorldActions::QueueOnThing(thing, [destroy = destroyDropped](CWorld *, CThing *thing) {
      // swords are put away instead of dropped without it
      if (!CodePatches::Set(CodePatches::DropSheathed, true))
        return;
      dropUpdates = 300;
      CCreatureAction_DropWeapon *drop =
          (CCreatureAction_DropWeapon *)GameMalloc(GameSize::CreatureAction);
      if (!drop)
        return;
      new (drop) CCreatureAction_DropWeapon(drop, thing);

      thing->SetCurrentAction((CTCBase *)drop);

      CTCCarrying *carrying = (CTCCarrying *)thing->GetTC(TCI_CARRYING);
      CThing *primarySlotThing = carrying ? carrying->GetThingInPrimarySlot() : nullptr;
      if (destroy && primarySlotThing) {
        CTCInventoryItem *item =
            (CTCInventoryItem *)primarySlotThing->GetTC(TCI_INVENTORY_ITEM);
        if (item)
          item->RemoveFromInventory();
      }
    });
}

static void DrawDropCarried(CThing *thing, bool destroyDropped) {
  PatchGuard guard(CodePatches::DropSheathed);
  if (ImGui::Button(
          GetLang()
              .ReadString("Actions", "act_drop_carried", "Drop Carried")
              .c_str()))
    DropCarried(thing, destroyDropped);
}

void FableMenu::DrawActionsCollapse(CThing *thing) {
  DrawAnimationCollapse(thing);

  ImGui::Separator();
  ImGui::Text(
      "%s", GetLang().ReadString("Actions", "act_carrying", "Carrying").c_str());
  ImGui::Separator();

  static bool destroyDropped = false;
  ImGui::Checkbox(GetLang()
                      .ReadString("Actions", "act_destroy_dropped",
                                  "Destroy Dropped Weapon")
                      .c_str(),
                  &destroyDropped);
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Actions", "act_destroy_help",
      "When dropping a weapon, also removes the equipped item from inventory. This can permanently remove the item.").c_str());
  if (ImGui::Button(GetLang()
                        .ReadString("Actions", "act_take_crate", "Take Crate")
                        .c_str())) {
    FableMenu::TakeActionItem(thing,
                              (char *)"OBJECT_CRATE_SMALL_EXPLOSIVE_01_USABLE");
  }
  ImGui::SameLine();
  DrawDropCarried(thing, destroyDropped);
  ImGui::Separator();
  if (ImGui::Button(GetLang()
                        .ReadString("Actions", "act_finish_action",
                                    "Finish Current Action")
                        .c_str())) {
    WorldActions::QueueOnThing(thing, [](CWorld *, CThing *thing) { thing->FinishCurrentAction(); });
  }
}

// Values of the thing that the clipboard text carries
static ThingText::Values CopiedValues(CThing *thing) {
  ThingText::Values values;
  ThingTransform::State state;
  if (ThingTransform::Read(thing, state)) {
    values.hasPosition = true;
    values.position = state.position;
    if (ThingTransform::CanRotate(thing)) {
      values.hasOrientation = true;
      values.orientation = state.orientation;
    }
  }
  if (std::isfinite(thing->m_fMaxHealth) && std::isfinite(thing->m_fHealth) && thing->m_fMaxHealth >= 1.0f) {
    values.hasHealth = values.hasMaxHealth = true;
    values.health = thing->m_fHealth;
    values.maxHealth = thing->m_fMaxHealth;
  }
  return values;
}

static void Say(const char *key, const char *text) {
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification("%s", GetLang().ReadString("Physics", key, text).c_str());
}

void CopyThing(CThing *thing) {
  const std::string text = ThingText::Format(CopiedValues(thing));
  if (text.empty() || !SetClipboardText(text.c_str()))
    return;
  Say("phys_copied", "Copied");
}

// Puts what the text carries on the thing; what the thing cannot take is skipped.
// False, and nothing changes, if the text is not ours
static bool PasteValues(CThing *thing, const std::string &text) {
  ThingText::Values values;
  if (!ThingText::Parse(text, values))
    return false;
  ThingTransform::State state;
  const bool place = ThingTransform::CanWrite(thing) && ThingTransform::Read(thing, state);
  bool write = false;
  if (place && values.hasPosition) {
    if (!ThingTransform::MapLoadedAt(values.position)) {
      Say("phys_paste_far", "The map is not loaded there");
      return true;
    }
    state.position = values.position;
    write = true;
  }
  if (place && values.hasOrientation && ThingTransform::CanRotate(thing)) {
    state.orientation = values.orientation;
    write = true;
  }
  if (write && ThingTransform::Valid(state)) {
    WorldActions::QueueOnThing(thing, [state](CWorld *, CThing *thing) {
      if (!(reinterpret_cast<unsigned char *>(thing)[0x91] & 1))
        ThingTransform::Write(thing, state);
    });
  }
  if (values.hasMaxHealth && thing->m_fMaxHealth >= 1.0f)
    thing->m_fMaxHealth = values.maxHealth;
  if (values.hasHealth && thing->m_fMaxHealth >= 1.0f) {
    thing->m_fHealth = values.health;
    if (thing->m_fHealth > thing->m_fMaxHealth)
      thing->m_fMaxHealth = thing->m_fHealth;
  }
  Say("phys_pasted", "Pasted");
  return true;
}

void PasteThing(CThing *thing) {
  std::string text;
  if (!GetClipboardText(text) || !PasteValues(thing, text))
    Say("phys_paste_bad", "The clipboard has no values to paste");
}

bool PasteIntoField(CThing *thing) {
  if (!ImGui::IsItemActive() || !ImGui::GetIO().KeyCtrl || !ImGui::IsKeyPressed(ImGuiKey_V, false))
    return false;
  std::string text;
  ThingText::Values values;
  if (!GetClipboardText(text) || !ThingText::Parse(text, values) || !PasteValues(thing, text))
    return false;
  ImGui::ClearActiveID();
  return true;
}

void FableMenu::DrawPhysicsCollapse(CThing *thing) {
  ImGui::Separator();
  ImGui::Text("%s", GetLang().ReadString("Physics", "phys_xyz", "X | Y | Z").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Physics", "phys_coordinates_help",
      "Position and velocity use world coordinates; Forward and Up set orientation vectors. Incorrect values can move or rotate an entity unexpectedly.").c_str());
  ImGui::Separator();
  CTCPhysicsStandard *physics = (CTCPhysicsStandard *)thing->GetTC(TCI_PHYSICS);
  if (!physics)
    return;
  // Position and orientation go through the game's reset calls from the next world update, a plain
  // write would leave the thing sliding from its old place
  ThingTransform::State state;
  const bool writable = ThingTransform::CanWrite(thing) && ThingTransform::Read(thing, state);
  if (!writable) {
    state.position = *physics->GetPosition();
    state.orientation = *physics->GetRHSet();
  }
  bool moved = false;
  if (ImGui::Button(GetLang().ReadString("Physics", "phys_copy", "Copy").c_str()))
    CopyThing(thing);
  ImGui::SameLine();
  if (ImGui::Button(GetLang().ReadString("Physics", "phys_paste", "Paste").c_str()))
    PasteThing(thing);
  ImGui::BeginDisabled(!writable);
  ImGui::BeginGroup();
  moved |= ImGui::InputFloat3(
      GetLang().ReadString("Physics", "phys_position", "Position").c_str(),
      &state.position.X);
  ImGui::EndGroup();
  // Ctrl+V in the field takes the whole text; a single number still goes to the field
  if (writable && PasteIntoField(thing))
    moved = false;
  ImGui::EndDisabled();
  if (thing->HasTC(TCI_HERO_STATS)) {
    CVector velocity = *physics->GetVelocity();
    if (ImGui::InputFloat3(
            GetLang().ReadString("Physics", "phys_velocity", "Velocity").c_str(),
            &velocity.X) &&
        ThingTransform::Valid(velocity))
      *physics->GetVelocity() = velocity;
  }
  ImGui::Separator();
  ImGui::BeginDisabled(!writable || !ThingTransform::CanRotate(thing));
  moved |= ImGui::InputFloat3(
      GetLang().ReadString("Physics", "phys_forward", "Forward").c_str(),
      &state.orientation.Forward.X);
  moved |= ImGui::InputFloat3(GetLang().ReadString("Physics", "phys_up", "Up").c_str(),
                              &state.orientation.Up.X);
  ImGui::EndDisabled();
  if (moved && writable) {
    WorldActions::QueueOnThing(thing, [state](CWorld *, CThing *thing) {
      if (!(reinterpret_cast<unsigned char *>(thing)[0x91] & 1))
        ThingTransform::Write(thing, state);
    });
  }
  ImGui::Separator();

  bool isPhysicsEnabled = physics->IsPhysicsEnabled();

  if (ImGui::Checkbox(
          GetLang()
              .ReadString("Physics", "phys_enable_phys", "Enable Physics")
              .c_str(),
          &isPhysicsEnabled)) {
    QueueOnTC<CTCPhysicsStandard>(thing, TCI_PHYSICS, [isPhysicsEnabled](CTCPhysicsStandard *physics) {
      physics->EnablePhysics(isPhysicsEnabled);
    });
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Physics", "phys_enable_help",
      "Controls this entity's physics simulation. Disabling it can stop normal movement or interactions.").c_str());
}

void SameLineIfFits(const std::string &label) {
  ImGui::SameLine();
  const float width = ImGui::CalcTextSize(label.c_str(), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
  if (width > ImGui::GetContentRegionAvail().x)
    ImGui::NewLine();
}

static void DrawMapMark(CThing *thing) {
  MapMarks::Seen(thing);
  bool pinned = MapMarks::Pinned(thing);
  if (ImGui::Checkbox(GetLang().ReadString("MapMark", "pin", "Mark on the mini-map").c_str(), &pinned))
    MapMarks::Pin(thing, pinned);
  ImGui::SameLine();
  if (ImGui::Checkbox(GetLang().ReadString("MapMark", "selected", "Show all open cards").c_str(),
                      &SettingsMgr->bMarkSelected))
    SettingsMgr->SaveMarkSelected();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("MapMark", "help",
      "A red dot on the mini-map. The first box keeps it after the card is closed; the second marks everything whose card is open. The marks are lost when the area is loaded again.").c_str());
}

// The weapons this one draws in a fight instead of those of its kind
static void DrawCombatWeapons(CThing *creature, const char *selected) {
  CPlayer *plr = Game::MainPlayer();
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (!NpcWeapons::Available() || !defs || !plr || creature == plr->GetCharacterThing())
    return;
  const bool ranged = WeaponChoice::IsRanged(selected);
  const WeaponChoice::Own own = NpcWeapons::Own(creature);
  const WeaponChoice::Choice choice = NpcWeapons::Get(creature);
  const bool usable = !WeaponChoice::IsShield(selected) && (ranged ? own.ranged : own.melee) > 0;

  ImGui::BeginDisabled(!usable);
  if (ImGui::Button(GetLang().ReadString("CrtData", "cd_fight_with", "Fight with this weapon").c_str())) {
    WorldActions::QueueOnThing(creature, [selected, ranged](CWorld *, CThing *creature) {
      CGameDefinitionManager *manager = CGameDefinitionManager::GetDefinitionManager();
      if (!manager)
        return;
      CCharString name((char *)selected);
      const int weapon = manager->GetDefGlobalIndexFromName(&name);
      if (NpcWeapons::Set(creature, ranged, weapon))
        LogInfo("A creature now fights with %s", selected);
    });
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(!choice.melee && !choice.ranged);
  if (ImGui::Button(GetLang().ReadString("CrtData", "cd_fight_own", "Own weapons").c_str()))
    NpcWeapons::Reset(creature);
  ImGui::EndDisabled();
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_fight_help",
      "A creature draws the weapons of its kind, whatever you put on its back. This makes this one draw the selected weapon instead, from the next time it unsheathes. A melee or ranged weapon can only replace one its kind has. Lost when the area is loaded again.").c_str());

  if (choice.melee)
    ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_fight_melee_set", "Melee weapon replaced").c_str());
  if (choice.ranged)
    ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_fight_ranged_set", "Ranged weapon replaced").c_str());
}

// CThingAICreature keeps its CAIBrain at +0x1a8, the brain its definition at +0x90
static const void *CreatureBrainDef(CThing *creature) {
  __try {
    auto *brain = *reinterpret_cast<unsigned char **>(
        reinterpret_cast<unsigned char *>(creature) + 0x1a8);
    if (!brain || *reinterpret_cast<unsigned int *>(brain) != 0x12780c4)
      return nullptr;
    return *reinterpret_cast<void **>(brain + 0x90);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

static std::string DefName(const void *def) {
  auto *manager = reinterpret_cast<unsigned char *>(
      CGameDefinitionManager::GetDefinitionManager());
  if (!manager)
    return "";
  const DefEntry *entry = FindDefEntry(
      *reinterpret_cast<const DefEntry ***>(manager + 0xa4),
      *reinterpret_cast<const DefEntry ***>(manager + 0xa8), def);
  if (!entry)
    return "";
  CCharString buffer;
  CDefString::GetString(&buffer, entry->name);
  const char *name = buffer.unk ? buffer.GetStringData() : nullptr;
  return name ? name : "";
}

std::string CreatureBrain(CThing *creature) { return DefName(CreatureBrainDef(creature)); }

// The translation, or the name itself, or unknown for something without one
static const std::string &ShownName(const std::map<std::string, Translation> &map,
                                    const std::string &name, const std::string &unknown) {
  const std::string *translated = TranslationOf(map, name);
  return translated ? *translated : name.empty() ? unknown : name;
}

static int FactionIndex(const void *faction) {
  if (!faction)
    return -1;
  // same lookup as CTCEnemy::SetFaction
  auto *world = reinterpret_cast<unsigned char *>(Game::World());
  void *factions = world ? *reinterpret_cast<void **>(world + 0x54) : nullptr;
  if (!factions)
    return -1;
  for (int i = 0; i < IM_ARRAYSIZE(szFactions); ++i) {
    CCharString name((char *)szFactions[i]);
    if (CallMethodAndReturn<const void *, 0x6B93D0, void *, CCharString *>(
            factions, &name) == faction)
      return i;
  }
  return -1;
}

static void DrawBodyguard(CThing *creature) {
  if (!Bodyguards::Can(creature))
    return;
  if (Bodyguards::Is(creature)) {
    if (ImGui::Button(GetLang().ReadString("CrtData", "cd_guard_dismiss", "Dismiss Bodyguard").c_str()))
      WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { Bodyguards::Dismiss(creature); });
  } else {
    const std::string &label = GetLang().ReadString("CrtData", "cd_guard_make", "Make Bodyguard");
    const bool pressed =
        creature->IsChild()
            ? ConfirmButton(label.c_str(),
                            GetLang()
                                .ReadString("Confirm", "confirm_guard_child",
                                            "The game was not made for children as bodyguards. It can crash or break "
                                            "quests and your savegame. Save to another slot first. Continue?")
                                .c_str())
        : Bodyguards::HasScript(creature)
            ? ConfirmButton(label.c_str(),
                            GetLang()
                                .ReadString("Confirm", "confirm_guard",
                                            "A quest is in charge of this character. Taking them away can break the "
                                            "quest and your savegame. Continue?")
                                .c_str())
            : ImGui::Button(label.c_str());
    if (pressed)
      WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { Bodyguards::Add(creature); });
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_guard_help",
      "The creature follows you, goes to other areas with you and fights your enemies; you can have several. Where the game lets no followers in, it stays behind and leaves you. Trolls, dragons and other giants fight for you but do not follow. Children fight too, but the game was not made for that and can crash. Dismissing it brings back its own behavior, and an enemy becomes an enemy again.").c_str());
}

static void DrawControl(CThing *creature) {
  const auto take = [creature] {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
      Possession::Take(creature);
      // the keys are for the creature from here on
      if (Possession::Active())
        GetMenu().m_bIsActive = false;
    });
  };
  if (Possession::Is(creature)) {
    if (ImGui::Button(GetLang().ReadString("CrtData", "cd_control_release", "Back to the Hero").c_str()))
      WorldActions::Queue([](CWorld *) { Possession::Release(); });
  } else if (Possession::Can(creature)) {
    if (ImGui::Button(GetLang().ReadString("CrtData", "cd_control", "Switch to Character").c_str())) {
      if (Bodyguards::HasScript(creature))
        AskConfirm("control");
      else
        take();
    }
  } else {
    return;
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_control_help",
      "The camera follows this character. E takes control: you play them with the keys you use for the hero (movement, run, strike, block, weapon, sneak), the mouse turns the camera, Ctrl walks. E again lets go and the camera only follows. Backspace gives the hero back. The hero stays where you left them and others can still reach them. The menu closes by itself; nothing is saved.").c_str());
  DrawConfirm("control", GetLang().ReadString("CrtData", "cd_control_quest",
      "A quest is in charge of this character. Playing them can break the quest and your savegame, and while the quest leads them they may not obey.").c_str(),
      take);
}

static void ObjectActions(CThing *object) {
  CTCBuyableHouse *buyableHouse =
      (CTCBuyableHouse *)object->GetTC(TCI_BUYABLE_HOUSE);

  ImGui::Separator();
  ImGui::Text(
      "%s", GetLang().ReadString("ObjData", "od_object", "Object").c_str());
  ImGui::Separator();

  const std::string &limboWarning = GetLang().ReadString(
      "Confirm", "confirm_limbo",
      "Showing or hiding it can break scripted scenes and your savegame. "
      "Continue?");
  if (ConfirmButton(
          GetLang().ReadString("ObjData", "od_show", "Show").c_str(),
          limboWarning.c_str())) {
    WorldActions::QueueOnThing(object, [](CWorld *, CThing *object) { object->SetInLimbo(0); });
  }
  ImGui::SameLine();
  if (ConfirmButton(
          GetLang().ReadString("ObjData", "od_hide", "Hide").c_str(),
          limboWarning.c_str())) {
    WorldActions::QueueOnThing(object, [](CWorld *, CThing *object) { object->SetInLimbo(1); });
  }
  if (ThingActions::CanTake(object)) {
    if (ImGui::Button(GetLang()
                          .ReadString("ObjData", "od_add_inventory",
                                      "Add To Inventory")
                          .c_str())) {
      ThingActions::AddToInventory(object);
    }
  }
  if (!buyableHouse) {
    // some things have no physics, or one that cannot be moved
    ImGui::BeginDisabled(!ThingTransform::CanWrite(object));
    if (ImGui::Button(GetLang()
                          .ReadString("ObjData", "od_teleport_to_player",
                                      "Teleport To Player Position")
                          .c_str())) {
      CVector position;
      if (ReadPosition(Game::Hero(), position))
        QueueMove(object, position);
    }
    ImGui::EndDisabled();
  }
  SameLineIfFits(GetLang().ReadString("ObjData", "od_teleport_player_to", "Teleport Player to position"));
  if (ImGui::Button(GetLang()
                        .ReadString("ObjData", "od_teleport_player_to",
                                    "Teleport Player to position")
                        .c_str())) {

    CVector position;
    if (ReadPosition(object, position))
      QueueMove(Game::Hero(), position);
  }
}

static void HouseFeatures(CThing *object) {
  CTCBuyableHouse *buyableHouse =
      (CTCBuyableHouse *)object->GetTC(TCI_BUYABLE_HOUSE);
  if (!buyableHouse)
    return;
  ImGui::Separator();
  ImGui::Text(
      "%s", GetLang()
          .ReadString("ObjData", "od_house_features", "House Features")
          .c_str());
  ImGui::Separator();
  bool isUsed = buyableHouse->isBuildingBeingUsed(0);
  ImGui::Text(
      GetLang()
          .ReadString("ObjData", "od_is_occupied", "Is Occupied: %s")
          .c_str(),
      isUsed ? GetLang().ReadString("ObjData", "od_is_yes", "Yes").c_str()
             : GetLang().ReadString("ObjData", "od_is_no", "No").c_str());

  const std::string &houseWarning = GetLang().ReadString(
      "Confirm", "confirm_house",
      "Changing who owns or lives in buildings can break your savegame. "
      "Continue?");
  if (ConfirmButton(
          GetLang()
              .ReadString("ObjData", "od_remove_owner", "Remove Owner")
              .c_str(),
          houseWarning.c_str())) {
    QueueOnTC<CTCBuyableHouse>(object, TCI_BUYABLE_HOUSE,
                               [](CTCBuyableHouse *house) { house->Evict(); });
  }
  ImGui::SameLine();
  if (ConfirmButton(
          GetLang()
              .ReadString("ObjData", "od_set_rented", "Set Rented")
              .c_str(),
          houseWarning.c_str())) {
    QueueOnTC<CTCBuyableHouse>(object, TCI_BUYABLE_HOUSE,
                               [](CTCBuyableHouse *house) { house->SetRented(true); });
  }
  SameLineIfFits(GetLang().ReadString("ObjData", "od_set_owned", "Set Owned By Player"));
  if (ConfirmButton(GetLang()
                        .ReadString("ObjData", "od_set_owned",
                                    "Set Owned By Player")
                        .c_str(),
                    houseWarning.c_str())) {
    QueueOnTC<CTCBuyableHouse>(object, TCI_BUYABLE_HOUSE,
                               [](CTCBuyableHouse *house) { house->SetOwnedByPlayer(true); });
  }
}

static void CreatureMain(FableMenu::CreatureDataWindow &window) {
  CThing *creature = window.creature;
  if (LimitedFloat(
          GetLang().ReadString("CrtData", "cd_health", "Health").c_str(),
          &creature->m_fHealth, 1.0f, InputLimits::maxHealth)) {
    if (creature->m_fHealth > creature->m_fMaxHealth)
      creature->m_fMaxHealth = creature->m_fHealth;
  }
  DrawDeathExperience(creature);
  if (ConfirmButton(
          GetLang().ReadString("CrtData", "cd_kill", "Kill").c_str(),
          GetLang()
              .ReadString("Confirm", "confirm_kill",
                          "Killing characters can break quests and your "
                          "savegame. Continue?")
              .c_str())) {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { creature->Kill(true); });
    window.isOpen = false;
  }
  SameLineIfFits(GetLang().ReadString("CrtData", "cd_teleport_to_player", "Teleport To Player Position"));
  ImGui::BeginDisabled(!ThingTransform::CanWrite(creature));
  if (ImGui::Button(GetLang()
                        .ReadString("CrtData", "cd_teleport_to_player",
                                    "Teleport To Player Position")
                        .c_str())) {
    CVector position;
    if (ReadPosition(Game::Hero(), position))
      QueueMove(creature, position);
  }
  ImGui::EndDisabled();
  SameLineIfFits(GetLang().ReadString("CrtData", "cd_teleport_player_to", "Teleport Player to position"));
  if (ImGui::Button(GetLang()
                        .ReadString("CrtData", "cd_teleport_player_to",
                                    "Teleport Player to position")
                        .c_str())) {

    CVector position;
    if (ReadPosition(creature, position))
      QueueMove(Game::Hero(), position);
  }
  if (ImGui::Button(
          (GetLang().ReadString("Actions", "act_finish_action", "Finish Current Action") +
           "##CreatureFinish")
              .c_str())) {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
      creature->FinishCurrentAction();
      creature->ClearQueuedActions();
    });
  }
  DrawBodyguard(creature);
  DrawControl(creature);
  DrawMapMark(creature);
}

static void CreatureLimbo(CThing *creature) {
  ImGui::Separator();
  ImGui::Text("%s", GetLang()
                  .ReadString("CrtData", "cd_limbo", "Limbo")
                  .c_str());
  ImGui::Separator();
  const std::string &limboWarning = GetLang().ReadString(
      "Confirm", "confirm_limbo",
      "Showing or hiding it can break scripted scenes and your savegame. "
      "Continue?");
  if (ConfirmButton(
          GetLang().ReadString("CrtData", "cd_show", "Show").c_str(),
          limboWarning.c_str())) {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { creature->SetInLimbo(0); });
  }
  ImGui::SameLine();
  if (ConfirmButton(
          GetLang().ReadString("CrtData", "cd_hide", "Hide").c_str(),
          limboWarning.c_str())) {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { creature->SetInLimbo(1); });
  }
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_limbo_help",
      "Show and Hide change the creature's limbo state; they do not finish its current action. Finish Current Action also clears its queued actions. Either can disrupt scripted behavior.").c_str());
  ImGui::Separator();
}

static void CreatureBehavior(FableMenu::CreatureDataWindow &window) {
  CThing *creature = window.creature;
  CWorld *behaviorWorld = Game::World();
  CGameScriptInterface *script =
      behaviorWorld ? behaviorWorld->GetScriptInterface() : nullptr;
  if (script) {
    bool canBeKilled = creature->CanBeKilled();
    if (ImGui::Checkbox(
            GetLang().ReadString("CrtData", "cd_can_be_killed", "Can Be Killed").c_str(),
            &canBeKilled)) {
      WorldActions::QueueOnThing(creature, [canBeKilled](CWorld *wrld, CThing *creature) {
        if (CGameScriptInterface *script = wrld->GetScriptInterface())
          script->EntitySetAsKillable(creature, canBeKilled);
      });
    }
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("CrtData", "cd_killable_help",
        "Changes the creature's killable flags. Other game rules may still prevent its death; killing important characters may disrupt quests.").c_str());
  }
  ImGui::Separator();
  ImGui::Text(
      "%s", GetLang().ReadString("CrtData", "cd_brain", "Brain").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_brain_help",
      "Changes the creature's behavior definition. An unsuitable definition can disrupt its reactions or scripts; save before experimenting.").c_str());
  ImGui::Separator();
  const std::string unknown =
      GetLang().ReadString("CrtData", "cd_unknown", "Unknown");

  const void *brainDef = CreatureBrainDef(creature);
  if (brainDef != window.brainDef) {
    window.brainDef = brainDef;
    window.brainName = DefName(brainDef);
  }

  static SearchList brains;
  SearchPick brainPick;
  // any other definition would crash the creature
  if (SearchCombo("##CreatureBrain", ShownName(brain_dir, window.brainName, unknown),
                  brains.Get([](SearchRows &rows) {
                    for (const char *name : szBrainNames)
                      AddSearchRow(rows, 0, ListName(brain_dir, name), name);
                  }), -1, brainPick, true) && brainPick.value.rfind("BRAIN_", 0) == 0)
    window.brainName = brainPick.value;

  ImGui::SameLine();
  ImGui::Text("%s", GetLang()
                  .ReadString("CrtData", "cd_brain_name", "Brain Name")
                  .c_str());

  ImGui::BeginDisabled(window.brainName.empty());
  // a fighting brain reads the creature's targeting component without checking it is there
  const std::string setBrain =
      GetLang().ReadString("CrtData", "cd_set_brain", "Set Brain");
  const bool noTargeting = !creature->HasTC(TCI_TARGETING);
  const bool setBrainPressed =
      noTargeting
          ? ConfirmButton(
                setBrain.c_str(),
                GetLang()
                    .ReadString("Confirm", "confirm_targeting",
                                "This creature cannot target anyone. A fighting brain can crash the game. Continue?")
                    .c_str(),
                {-FLT_MIN, 0})
          : ImGui::Button(setBrain.c_str(), {-FLT_MIN, 0});
  if (setBrainPressed)
    ThingActions::ChangeBrain(creature, window.brainName);
  ImGui::EndDisabled();

  ImGui::Separator();
  ImGui::Text(
      "%s", GetLang().ReadString("CrtData", "cd_combat", "Combat").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_combat_help",
      "Selects the creature's combat definition. An incompatible choice can produce unexpected combat behavior.").c_str());
  ImGui::Separator();

  CTCCombat *combatTC = (CTCCombat *)creature->GetTC(TCI_COMBAT);
  const void *combatDef = combatTC ? combatTC->GetCombatTypeDef() : nullptr;
  if (combatDef != window.combatDef) {
    window.combatDef = combatDef;
    window.combatName = DefName(combatDef);
  }

  static SearchList styles;
  SearchPick stylePick;
  if (SearchCombo("##CreatureAttackStyle", ShownName(attack_dir, window.combatName, unknown),
                  styles.Get([](SearchRows &rows) {
                    for (const char *name : szAttackStyleNames)
                      AddSearchRow(rows, 0, ListName(attack_dir, name), name);
                  }), -1, stylePick, true) &&
      (stylePick.value.find("ATTACK_STYLE") != std::string::npos ||
       stylePick.value.find("COMBAT_TYPE") != std::string::npos))
    window.combatName = stylePick.value;

  ImGui::SameLine();
  ImGui::Text("%s", GetLang()
                  .ReadString("CrtData", "cd_combat_name", "Combat Name")
                  .c_str());

  ImGui::BeginDisabled(window.combatName.empty());
  if (ImGui::Button(
          GetLang()
              .ReadString("CrtData", "cd_set_combat", "Set Combat")
              .c_str(),
          {-FLT_MIN, 0})) {
    ThingActions::ChangeCombatStyle(creature, window.combatName);
  }
  ImGui::EndDisabled();

  if (creature->HasTC(TCI_ENEMY)) {
    ImGui::Separator();
    ImGui::Text(
        "%s", GetLang().ReadString("CrtData", "cd_faction", "Faction").c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("CrtData", "cd_faction_help",
        "Changes the creature's faction, which can affect its relationships and hostility. Quest scripts may depend on the original faction.").c_str());
    ImGui::Separator();
    CThing *playerCharacter = Game::Hero();
    CTCEnemy *enemy = (CTCEnemy *)creature->GetTC(TCI_ENEMY);

    bool isEnemy = playerCharacter && enemy->IsEnemyOf(playerCharacter);
    ImGui::Text(
        GetLang()
            .ReadString("CrtData", "cd_is_enemy", "Is Hero Enemy: %s")
            .c_str(),
        isEnemy
            ? GetLang().ReadString("CrtData", "cd_is_yes", "Yes").c_str()
            : GetLang().ReadString("CrtData", "cd_is_no", "No").c_str());

    int &factionID = window.factionID;

    if (enemy->GetFaction() != window.faction) {
      window.faction = enemy->GetFaction();
      factionID = FactionIndex(window.faction);
    }

    static SearchList factions;
    SearchPick pick;
    if (SearchCombo("##CreatureFaction",
                    factionID < 0 ? unknown : ListName(factions_dir, szFactions[factionID]),
                    factions.Get([](SearchRows &rows) {
                      for (int i = 0; i < IM_ARRAYSIZE(szFactions); ++i)
                        AddSearchRow(rows, i, ListName(factions_dir, szFactions[i]), szFactions[i]);
                    }), factionID, pick))
      factionID = pick.id;
    ImGui::SameLine();
    ImGui::Text(
        "%s", GetLang()
            .ReadString("CrtData", "cd_faction_name", "Faction Name")
            .c_str());
    ImGui::BeginDisabled(factionID < 0);
    if (ImGui::Button(
            GetLang()
                .ReadString("CrtData", "cd_set_faction", "Set Faction")
                .c_str(),
            {-FLT_MIN, 0})) {
      ThingActions::ChangeFaction(creature, factionID);
    }
    ImGui::EndDisabled();
  }
}

static void CreatureModes(CThing *creature) {
  static int creatureModeID = 0;
  CTCCreatureModeManager *modeManager =
      (CTCCreatureModeManager *)creature->GetTC(TCI_ENTITY_MODE_MANAGER);
  ImGui::BeginDisabled(!modeManager);

  static ListNames modeList;
  const std::vector<std::string> &modeNames =
      modeList.Get(IM_ARRAYSIZE(szCreatureModeNames), [](int i) -> std::string {
        const std::string *name = TranslationOf(creature_modes_dir, std::to_string(i));
        return name ? *name : szCreatureModeNames[i];
      });

  SearchPick pick;
  if (SearchCombo(GetLang().ReadString("CrtData", "cd_mode_name", "Mode Name").c_str(),
                  modeNames[creatureModeID], [&modeNames](SearchRows &rows) {
                    for (int i = 0; i < IM_ARRAYSIZE(szCreatureModeNames); ++i)
                      AddSearchRow(rows, i, modeNames[i], szCreatureModeNames[i]);
                  }, creatureModeID, pick))
    creatureModeID = pick.id;
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("CrtData", "cd_modes_help",
      "Adds or removes the selected creature mode. Reset removes active modes and restores the default; changing modes may disrupt behavior.").c_str());

  NCreatureMode::EMode creatureMode =
      (NCreatureMode::EMode)creatureModeID;

  if (ImGui::Button(GetLang()
                        .ReadString("CrtData", "cd_add_mode", "Add Mode")
                        .c_str())) {
    QueueOnTC<CTCCreatureModeManager>(
        creature, TCI_ENTITY_MODE_MANAGER,
        [creatureMode](CTCCreatureModeManager *modes) { modes->AddMode(creatureMode); });
  }
  ImGui::SameLine();
  if (ImGui::Button(
          GetLang()
              .ReadString("CrtData", "cd_remove_mode", "Remove Mode")
              .c_str())) {
    QueueOnTC<CTCCreatureModeManager>(
        creature, TCI_ENTITY_MODE_MANAGER,
        [creatureMode](CTCCreatureModeManager *modes) { modes->RemoveMode(creatureMode); });
  }
  if (ImGui::Button(
          GetLang()
              .ReadString("CrtData", "cd_reset_modes", "Reset Modes")
              .c_str(),
          {-FLT_MIN, 0})) {
    ThingActions::ResetModes(creature);
  }
  ImGui::EndDisabled();
}

static void CreatureCarrying(FableMenu::CreatureDataWindow &window) {
  CThing *creature = window.creature;
  int &selectedCarrySlot = window.selectedCarrySlot;
  int &selectedWeaponID = window.selectedWeaponID;
  CTCCarrying *carry = (CTCCarrying *)creature->GetTC(TCI_CARRYING);
  if (!carry) {
    ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_hands_unavailable", "Hand slot data unavailable.").c_str());
  } else {
  bool isCarryWeapon = carry->IsCarryingWeapon(creature);

  ImGui::Text(
      GetLang()
          .ReadString("CrtData", "cd_is_carrying",
                      "Is Carrying Weapons: %s")
          .c_str(),
      isCarryWeapon
          ? GetLang().ReadString("CrtData", "cd_is_yes", "Yes").c_str()
          : GetLang().ReadString("CrtData", "cd_is_no", "No").c_str());

  for (int hand = 0; hand < ThingActions::hands; ++hand) {
    const std::string held = ThingActions::Held(creature, hand);
    ImGui::Text("%s: %s", ThingActions::HandName(hand).c_str(),
                held.empty() ? GetLang().ReadString("CrtData", "cd_slot_empty", "Empty").c_str() : held.c_str());
  }

  ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_add_weapon_choice", "Item to add").c_str());

  // weapons first, then the things the hero can hold
  const int numWeapons = IM_ARRAYSIZE(szCreatureWeapons);
  const std::vector<std::string> &choiceNames = ThingActions::HoldChoices();

  SearchPick pick;
  if (SearchCombo("##WeaponType", choiceNames[selectedWeaponID], [&](SearchRows &rows) {
        for (int i = 0; i < (int)choiceNames.size(); ++i)
          AddSearchRow(rows, i, choiceNames[i], ThingActions::ChoiceName(i));
      }, selectedWeaponID, pick))
    selectedWeaponID = pick.id;
  const bool plainThing = !ThingActions::ChoiceIsWeapon(selectedWeaponID);
  // those only go into one of the hands
  if (plainThing && selectedCarrySlot > 1)
    selectedCarrySlot = 0;
  ImGui::RadioButton(
      GetLang()
          .ReadString("CrtData", "cd_right_hand", "Right Hand")
          .c_str(),
      &selectedCarrySlot, 0);
  ImGui::SameLine();
  ImGui::RadioButton(
      GetLang()
          .ReadString("CrtData", "cd_left_hand", "Left Hand")
          .c_str(),
      &selectedCarrySlot, 1);
  ImGui::BeginDisabled(plainThing);
  ImGui::SameLine();
  ImGui::RadioButton(
      GetLang()
          .ReadString("CrtData", "cd_both_hands", "Both Hands")
          .c_str(),
      &selectedCarrySlot, 2);
  ImGui::RadioButton(ThingActions::HandName(2).c_str(), &selectedCarrySlot, 3);
  ImGui::SameLine();
  ImGui::RadioButton(ThingActions::HandName(3).c_str(), &selectedCarrySlot, 4);
  ImGui::EndDisabled();
  // 2 is both hands, the sheathes come after it
  const int carrySlot = selectedCarrySlot < 2 ? selectedCarrySlot : selectedCarrySlot - 1;

  if (ImGui::Button(
          GetLang()
              .ReadString("CrtData", "cd_add_thing", "Add Thing")
              .c_str())) {
    // the radio buttons have both hands as their third
    ThingActions::Hold(creature, selectedCarrySlot == 2 ? ThingActions::bothHands : carrySlot, selectedWeaponID);
  }
  ImGui::SameLine();
  if (ImGui::Button(
          GetLang()
              .ReadString("CrtData", "cd_remove_thing", "Remove Thing")
              .c_str())) {
    if (selectedCarrySlot != 2)
      ThingActions::Empty(creature, carrySlot);
  }
  if (!plainThing)
    DrawCombatWeapons(creature, szCreatureWeapons[selectedWeaponID]);
  }
}

// a dowry of this character alone, over the sum of its group
static void WifeOwnDowry(const WifeDowry::Group &group) {
  using WifeDowryRule::Choice;
  const std::string &own = GetLang().ReadString("CrtData", "cd_dowry_own_group", "As in its group");
  const std::string &sumOfOwn = GetLang().ReadString("CrtData", "cd_dowry_own_sum", "Own sum");
  const auto otherName = [](int number) {
    char name[128];
    snprintf(name, sizeof(name),
             GetLang().ReadString("CrtData", "cd_dowry_other", "%d gold (group %d)").c_str(),
             WifeDowry::GroupSum(number), number);
    return std::string(name);
  };

  const std::string preview = group.own.kind == Choice::None  ? own
                              : group.own.kind == Choice::Sum ? sumOfOwn
                                                              : otherName(group.own.value);
  ImGui::PushItemWidth(ImGui::GetFontSize() * 12.0f);
  if (ImGui::BeginCombo(GetLang().ReadString("CrtData", "cd_dowry_own", "Dowry of this character").c_str(),
                        preview.c_str())) {
    if (ImGui::Selectable(own.c_str(), group.own.kind == Choice::None))
      WifeDowry::SetOwn(group, {Choice::None, 0});
    // the own sum starts from what the character gets now
    if (ImGui::Selectable(sumOfOwn.c_str(), group.own.kind == Choice::Sum) && group.own.kind != Choice::Sum)
      WifeDowry::SetOwn(group, {Choice::Sum, WifeDowryRule::Paid(group.sum, group.own, WifeDowry::GroupSum)});
    for (const WifeDowryRule::GameGroup &other : WifeDowryRule::gameGroups) {
      if (other.number == group.number)
        continue;
      if (ImGui::Selectable(otherName(other.number).c_str(),
                            group.own.kind == Choice::OtherGroup && group.own.value == other.number))
        WifeDowry::SetOwn(group, {Choice::OtherGroup, other.number});
    }
    ImGui::EndCombo();
  }
  ImGui::PopItemWidth();
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("CrtData", "cd_dowry_own_help",
                                 "Counts for this character only, the others of the group get their usual dowry. "
                                 "Kept by the menu, also after the game is restarted.")
                     .c_str());

  if (group.own.kind == Choice::Sum) {
    int sum = group.own.value;
    ImGui::PushItemWidth(ImGui::GetFontSize() * 7.0f);
    if (LimitedInt(GetLang().ReadString("CrtData", "cd_dowry_own_gold", "Own dowry").c_str(), &sum, 0,
                   InputLimits::maxGold))
      WifeDowry::SetOwn(group, {Choice::Sum, sum});
    ImGui::PopItemWidth();
  }
  ImGui::BeginDisabled(group.own.kind == Choice::None);
  if (ImGui::Button(GetLang().ReadString("CrtData", "cd_dowry_own_reset", "Reset own dowry").c_str()))
    WifeDowry::SetOwn(group, {Choice::None, 0});
  ImGui::EndDisabled();
}

static void WifeDowryGroup(CThing *creature) {
  WifeDowry::Group group;
  if (!WifeDowry::Find(creature, group))
    return;
  ImGui::Text(GetLang().ReadString("CrtData", "cd_dowry_group", "Dowry group %d, %d gold in the game").c_str(),
              group.number, group.original);
  ImGui::SameLine();
  ShowHelpMarker(GetLang()
                     .ReadString("CrtData", "cd_dowry_help",
                                 "The sum is shared by all characters of the group and is kept by the menu, "
                                 "also after the game is restarted. The hero gets it at the wedding.")
                     .c_str());
  int sum = group.sum;
  ImGui::PushItemWidth(ImGui::GetFontSize() * 7.0f);
  if (LimitedInt(GetLang().ReadString("CrtData", "cd_dowry_sum", "Dowry of the group").c_str(), &sum, 0,
                 InputLimits::maxGold))
    WifeDowry::Set(group, sum);
  ImGui::PopItemWidth();
  ImGui::SameLine();
  ImGui::BeginDisabled(group.sum == group.original);
  if (ImGui::Button(GetLang().ReadString("CrtData", "cd_dowry_reset", "Reset dowry").c_str()))
    WifeDowry::Set(group, -1);
  ImGui::EndDisabled();
  if (group.uid)
    WifeOwnDowry(group);
}

static void CreatureWife(CThing *creature) {
  CTCWife *wife = (CTCWife *)creature->GetTC(TCI_WIFE);

  WifeDowryGroup(creature);

  const std::string &marryable = GetLang().ReadString("CrtData", "cd_set_marryable", "Set As Marryable");
  const bool oddSpouse = ThingActions::OddSpouse(creature);
  const bool setMarryable =
      oddSpouse ? ConfirmButton(marryable.c_str(),
                                GetLang()
                                    .ReadString("Confirm", "confirm_marryable",
                                                "The game was not made for a marriage with this creature. It can "
                                                "crash or break your savegame. Save to another slot first. Continue?")
                                    .c_str(),
                                {-FLT_MIN, 0})
                : ImGui::Button(marryable.c_str(), {-FLT_MIN, 0});
  if (setMarryable) {
    ThingActions::MakeMarryable(creature);
  }

  if (!wife) {
    ImGui::BeginDisabled();
  }

  if (ImGui::Button(
          GetLang().ReadString("CrtData", "cd_marry", "Marry").c_str(),
          {-FLT_MIN, 0})) {
    ThingActions::Marry(creature);
  }

  bool isSexDisabled = creature->IsChild() && wife;

  if (isSexDisabled) {
    ImGui::BeginDisabled();
  }

  if (ImGui::Button(GetLang()
                        .ReadString("CrtData", "cd_have_sex", "Have Sex")
                        .c_str(),
                    {-FLT_MIN, 0})) {
    QueueOnTC<CTCWife>(creature, TCI_WIFE, [](CTCWife *wife) { wife->HaveSex(); });
  }

  if (isSexDisabled) {
    ImGui::EndDisabled();
  }

  if (ImGui::Button(GetLang()
                        .ReadString("CrtData", "cd_divorce", "Divorce")
                        .c_str(),
                    {-FLT_MIN, 0})) {
    QueueOnTC<CTCWife>(creature, TCI_WIFE, [](CTCWife *wife) { wife->Divorce(); });
  }

  if (!wife) {
    ImGui::EndDisabled();
  }
}

static void CreatureLook(FableMenu::CreatureDataWindow &window) {
  CThing *creature = window.creature;
  DrawCharacterModels(creature, false);
  if (DeveloperMode())
    DrawEyeModels(creature, false);
  if (creature != Game::Hero())
    DrawWeaponModels(creature, false);
  DrawCustomModel(creature, window.customModelId, false);
  GetMenu().DrawAppearanceCollapse(creature);
}

void FableMenu::DrawObjectData(const char *windowTitle, CThing *object,
                               ObjectDataWindow &window) {
  bool *isOpen = &window.isOpen;
  if (!object) {
    *isOpen = false;
  }
  if (*isOpen) {
    ImGui::SetNextWindowPos({700, 200}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({600, 400}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(windowTitle, isOpen)) {
      CardFocused(object, window.focused);
      ObjectActions(object);
      DrawMapMark(object);
      DrawContainer(object);
      DrawReadable(object);
      HouseFeatures(object);
      ImGui::Separator();
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("ObjData", "od_physics", "Physics")
                  .c_str())) {
        DrawPhysicsCollapse(object);
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("ObjData", "od_appearance", "Appearance")
                  .c_str())) {
        DrawCustomModel(object, window.customModelId, true);
        DrawAppearanceCollapse(object);
      }
      ImGui::End();
    }
  }
}

void FableMenu::DrawCreatureData(const char *windowTitle,
                                 CreatureDataWindow &window) {
  CThing *creature = window.creature;
  bool *isOpen = &window.isOpen;
  if (!creature)
    return;
  if (*isOpen) {
    ImGui::SetNextWindowPos({700, 200}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({600, 500}, ImGuiCond_FirstUseEver);

    if (ImGui::Begin(windowTitle, isOpen)) {
      CardFocused(creature, window.focused);
      ImGui::Separator();
      ImGui::Text("%s", GetLang().ReadString("CrtData", "cd_data", "Data").c_str());
      ImGui::Separator();
      CreatureMain(window);
      CreatureLimbo(creature);
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Opinion", "op_text", "Opinion of the Hero")
                  .c_str())) {
        DrawOpinionCollapse(creature);
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("CrtData", "cd_behavior", "Behavior")
                  .c_str())) {
        CreatureBehavior(window);
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Physics", "phys_text", "Physics")
                  .c_str())) {
        DrawPhysicsCollapse(creature);
      }
      if (DeveloperMode() &&
          ImGui::CollapsingHeader(
              GetLang().ReadString("CrtData", "cd_modes", "Modes").c_str())) {
        CreatureModes(creature);
      }

      bool hasAnimationTC = creature->HasTC(TCI_ANIMATION);

      if (!hasAnimationTC) {
        ImGui::BeginDisabled();
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("CrtData", "cd_animations", "Animations")
                  .c_str())) {
        DrawAnimationCollapse(creature);
      }
      if (!hasAnimationTC) {
        ImGui::EndDisabled();
      }

      bool hasCarryngTC = creature->HasTC(TCI_CARRYING);

      if (!hasCarryngTC) {
        ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_hands_unavailable", "Hand slot data unavailable.").c_str());
        ImGui::BeginDisabled();
      }

      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("CrtData", "cd_carrying", "Carrying")
                  .c_str())) {
        CreatureCarrying(window);
      }

      if (!hasCarryngTC) {
        ImGui::EndDisabled();
      }

      if (ImGui::CollapsingHeader(
              GetLang().ReadString("CrtData", "cd_wife", "Wife").c_str())) {
        CreatureWife(creature);
      }
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Appearance", "ap_text", "Appearance")
                  .c_str())) {
        CreatureLook(window);
      }
      ImGui::End();
    }
  }
}

namespace {

const char *const handSlots[ThingActions::hands] = {"CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND",
                                                    "CARRY_SLOT_PRIMARY_SHEATHE",
                                                    "CARRY_SLOT_SECONDARY_SHEATHE"};

// -1 until the game knows its definitions
int HandSlot(int hand) {
  static int slots[ThingActions::hands] = {-1, -1, -1, -1};
  CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
  if (slots[hand] < 0 && defs) {
    CCharString name((char *)handSlots[hand]);
    slots[hand] = defs->GetDefGlobalIndexFromName(&name);
  }
  return slots[hand];
}

constexpr int weaponChoices = IM_ARRAYSIZE(szCreatureWeapons);

} // namespace

namespace ThingActions {

bool CanTake(CThing *object) { return object->HasTC(TCI_STOCK_ITEM) || object->HasTC(TCI_HERO_RECEIVE_ITEMS); }

void AddToInventory(CThing *object) {
  WorldActions::QueueOnThing(object, [](CWorld *, CThing *object) {
    CThing *playerCharacter = Game::Hero();
    if (!playerCharacter || (reinterpret_cast<unsigned char *>(object)[0x91] & 1))
      return;
    CCreatureAction_AddRealObjectToInventory *addToInventory =
        (CCreatureAction_AddRealObjectToInventory *)GameMalloc(GameSize::CreatureAction);
    if (!addToInventory)
      return;
    new (addToInventory) CCreatureAction_AddRealObjectToInventory(addToInventory, playerCharacter, object);
    playerCharacter->SetCurrentAction((CTCBase *)addToInventory);
  });
}

void ChangeBrain(CThing *creature, const std::string &brain) {
  WorldActions::QueueOnThing(creature, [brain](CWorld *, CThing *creature) {
    if (SetBrain(creature, brain.c_str()))
      LogInfo("Brain %s set, the creature now has %s", brain.c_str(), CreatureBrain(creature).c_str());
  });
}

void ChangeCombatStyle(CThing *creature, const std::string &style) {
  QueueOnTC<CTCCombat>(creature, TCI_COMBAT, [style](CTCCombat *combat) {
    CGameDefinitionManager *defManager = CGameDefinitionManager::GetDefinitionManager();
    CCharString combatName((char *)style.c_str());

    int combatType = 0;
    if (defManager)
      defManager->GetBrainDef(&combatName, &combatType);
    if (!combatType) {
      LogWarning("The game has no combat style %s", style.c_str());
      return;
    }
    combat->SetCombatType(&combatType);
  });
}

void ChangeFaction(CThing *creature, int faction) {
  if (faction < 0 || faction >= IM_ARRAYSIZE(szFactions))
    return;
  const char *name = szFactions[faction];
  QueueOnTC<CTCEnemy>(creature, TCI_ENEMY, [name](CTCEnemy *enemy) {
    CCharString factionName((char *)name);
    enemy->SetFaction(&factionName);
  });
}

int FactionOf(CThing *creature) {
  CTCEnemy *enemy = (CTCEnemy *)creature->GetTC(TCI_ENEMY);
  return enemy ? FactionIndex(enemy->GetFaction()) : -1;
}

std::string CombatStyle(CThing *creature) {
  CTCCombat *combat = (CTCCombat *)creature->GetTC(TCI_COMBAT);
  return combat ? DefName(combat->GetCombatTypeDef()) : std::string();
}

void ResetModes(CThing *creature) {
  QueueOnTC<CTCCreatureModeManager>(creature, TCI_ENTITY_MODE_MANAGER, [](CTCCreatureModeManager *modes) {
    for (int n = 0; n < IM_ARRAYSIZE(szCreatureModeNames); n++) {
      if (modes->IsModeActive((NCreatureMode::EMode)n))
        modes->RemoveMode((NCreatureMode::EMode)n);
    }
    modes->SetupDefaultMode();
  });
}

const std::string &HandName(int hand) {
  static const char *const keys[hands][2] = {{"cd_right_hand", "Right Hand"},
                                             {"cd_left_hand", "Left Hand"},
                                             {"cd_sheathe_first", "On the back (1)"},
                                             {"cd_sheathe_second", "On the back (2)"}};
  return GetLang().ReadString("CrtData", keys[hand][0], keys[hand][1]);
}

std::string Held(CThing *creature, int hand) {
  CTCCarrying *carry = (CTCCarrying *)creature->GetTC(TCI_CARRYING);
  const int slot = HandSlot(hand);
  CThing *item = carry && slot >= 0 ? carry->GetThingInCarrySlot(slot) : nullptr;
  if (!item)
    return std::string();
  CDefString name;
  CallMethod<0x4C7CC0, CThing *, CDefString *>(item, &name);
  CCharString buffer;
  CDefString::GetString(&buffer, name.tablePos);
  const char *internal = buffer.unk ? buffer.GetStringData() : nullptr;
  if (!internal || !*internal)
    return GetLang().ReadString("CrtData", "cd_slot_unavailable", "Unavailable");
  const std::string *translated = TranslationOf(weapons_dir, internal);
  if (!translated)
    translated = TranslationOf(object_dir, internal);
  return translated ? *translated : internal;
}

const std::vector<std::string> &HoldChoices() {
  static ListNames choices;
  return choices.Get(weaponChoices + HeroHands::numItems, [](int i) -> std::string {
    if (i < weaponChoices) {
      const auto found = weapons_dir.find(std::to_string(i));
      return found == weapons_dir.end() ? szCreatureWeapons[i] : found->second.translate;
    }
    const HeroHands::Item &item = HeroHands::items[i - weaponChoices];
    const std::string *found = TranslationOf(object_dir, item.object);
    return found ? *found : item.name;
  });
}

const char *ChoiceName(int choice) {
  return choice < weaponChoices ? szCreatureWeapons[choice] : HeroHands::items[choice - weaponChoices].object;
}

bool ChoiceIsWeapon(int choice) { return choice < weaponChoices; }

void Hold(CThing *creature, int hand, int choice) {
  if (choice < 0 || choice >= weaponChoices + HeroHands::numItems)
    return;
  const bool both = hand == bothHands;
  // a thing in both hands is picked up, the slot is not used then
  if (!ChoiceIsWeapon(choice) && (both || hand > 1))
    return;
  const char *weapon = ChoiceName(choice);
  const char *slotName = handSlots[both ? 0 : hand];
  const int index = HandSlot(both ? 0 : hand);
  WorldActions::QueueOnThing(creature, [weapon, slotName, both, index](CWorld *, CThing *creature) {
    CTCCarrying *carry = (CTCCarrying *)creature->GetTC(TCI_CARRYING);
    if (!carry)
      return;
    CGameDefinitionManager *defManager = CGameDefinitionManager::GetDefinitionManager();
    CCharString thingName((char *)weapon);
    int thingIndex = defManager ? defManager->GetDefGlobalIndexFromName(&thingName) : -1;
    CThing *thing = thingIndex > 0 ? CreateThing(thingIndex, creature->GetPosition(), 0, 0, 0, (char *)"obj")
                                   : nullptr;

    if (!thing) {
      LogWarning("Unable to create %s for a creature", weapon);
    } else if (!both && index < 0) {
      LogWarning("Carry slot %s not found", slotName);
      thing->Kill(0);
    } else if (!both) {
      if (!carry->IsCarrySlotFree(index)) {
        CThing *thingInSlot = carry->GetThingInCarrySlot(index);

        carry->RemoveThingInCarrySlot(index, true);
        if (thingInSlot)
          thingInSlot->Kill(0);
      }
      carry->AddThingInCarrySlot(thing, index, true);
    } else {
      creature->ClearQueuedActions();
      creature->FinishCurrentAction();
      // the game frees actions with its own allocator
      CCreatureAction_PickUpGenericBox *genericBox =
          (CCreatureAction_PickUpGenericBox *)GameMalloc(GameSize::CreatureAction);
      if (!genericBox)
        return;
      new (genericBox) CCreatureAction_PickUpGenericBox(genericBox, creature, thing);
      creature->SetCurrentAction((CTCBase *)genericBox);
    }
  });
}

void Empty(CThing *creature, int hand) {
  if (hand < 0 || hand >= hands)
    return;
  const int index = HandSlot(hand);
  if (index < 0)
    return;
  WorldActions::QueueOnThing(creature, [index](CWorld *, CThing *creature) {
    CTCCarrying *carry = (CTCCarrying *)creature->GetTC(TCI_CARRYING);
    if (!carry || carry->IsCarrySlotFree(index))
      return;
    CThing *thingInSlot = carry->GetThingInCarrySlot(index);
    carry->RemoveThingInCarrySlot(index, true);
    if (thingInSlot)
      thingInSlot->Kill(0);
  });
}

bool CanFightWith(CThing *creature, int choice) {
  CPlayer *plr = Game::MainPlayer();
  if (!NpcWeapons::Available() || !plr || creature == plr->GetCharacterThing() || !ChoiceIsWeapon(choice))
    return false;
  const char *name = szCreatureWeapons[choice];
  const WeaponChoice::Own own = NpcWeapons::Own(creature);
  return !WeaponChoice::IsShield(name) && (WeaponChoice::IsRanged(name) ? own.ranged : own.melee) > 0;
}

void FightWith(CThing *creature, int choice) {
  if (!CanFightWith(creature, choice))
    return;
  const char *selected = szCreatureWeapons[choice];
  const bool ranged = WeaponChoice::IsRanged(selected);
  WorldActions::QueueOnThing(creature, [selected, ranged](CWorld *, CThing *creature) {
    CGameDefinitionManager *manager = CGameDefinitionManager::GetDefinitionManager();
    if (!manager)
      return;
    CCharString name((char *)selected);
    const int weapon = manager->GetDefGlobalIndexFromName(&name);
    if (NpcWeapons::Set(creature, ranged, weapon))
      LogInfo("A creature now fights with %s", selected);
  });
}

void Marry(CThing *creature) {
  QueueOnTC<CTCWife>(creature, TCI_WIFE, [](CTCWife *wife) { wife->Marry(0); });
}

void MakeMarryable(CThing *creature) {
  WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
    if (creature->HasTC(TCI_WIFE))
      return;
    CCharString tcName((char *)"CTCWife");
    creature->AddTC(&tcName, 0, 0);
  });
}

bool OddSpouse(CThing *creature) {
  return creature->GetCreatureType() == NOT_HUMAN || !creature->HasTC(TCI_CREATURE_OPINION_OF_HERO);
}

int HeldChoice(CThing *creature, int hand) {
  CTCCarrying *carry = (CTCCarrying *)creature->GetTC(TCI_CARRYING);
  const int slot = HandSlot(hand);
  CThing *item = carry && slot >= 0 ? carry->GetThingInCarrySlot(slot) : nullptr;
  if (!item)
    return -1;
  CDefString name;
  CallMethod<0x4C7CC0, CThing *, CDefString *>(item, &name);
  CCharString buffer;
  CDefString::GetString(&buffer, name.tablePos);
  const char *internal = buffer.unk ? buffer.GetStringData() : nullptr;
  if (!internal)
    return -1;
  for (int i = 0; i < weaponChoices + HeroHands::numItems; ++i)
    if (!strcmp(ChoiceName(i), internal))
      return i;
  return -1;
}

void DrawDowry(CThing *creature) { WifeDowryGroup(creature); }

const std::string &AttitudeName(int attitude) {
  if (attitude < 0 || attitude >= OPINION_ATTITUDE_TYPE_LAST)
    attitude = OPINION_ATTITUDE_TYPE_NONE;
  return GetLang().ReadString("Opinion", attitudeKeys[attitude][0], attitudeKeys[attitude][1]);
}

int DeedCount() { return IM_ARRAYSIZE(opinionDeeds); }

const char *DeedKey(int deed) { return opinionDeeds[deed].key; }

const char *AttitudeKey(int attitude) { return attitudeKeys[attitude][0]; }

const std::string &DeedName(int deed) {
  return GetLang().ReadString("Opinion", opinionDeeds[deed].key, opinionDeeds[deed].name);
}

void DoDeed(CThing *creature, int deed) {
  if (deed < 0 || deed >= DeedCount())
    return;
  const EOpinionDeedType type = opinionDeeds[deed].type;
  WorldActions::QueueOnThing(creature, [type](CWorld *wrld, CThing *creature) {
    CPlayer *plr = Game::MainPlayer();
    CThing *hero = plr ? plr->GetCharacterThing() : nullptr;
    CGameScriptInterface *script = wrld->GetScriptInterface();
    if (hero && script)
      script->EntityPostOpinionDeedToRecipient(hero, type, creature);
  });
}

void ApplyLook(CThing *thing, const Look &look, int parts) {
  CRGBAFloat colour(look.colour[0], look.colour[1], look.colour[2], look.colour[3]);
  CRGBAFloat glow(look.highlightColour[0], look.highlightColour[1], look.highlightColour[2],
                  look.highlightColour[3]);
  QueueOnTC<CTCGraphicAppearance>(
      thing, TCI_GRAPHIC_APPEARANCE_NEW,
      [colour, glow, look, parts](CTCGraphicAppearance *ga) mutable {
        if (parts & lookAlpha)
          ga->SetAlpha(look.alpha);
        if (parts & lookColour)
          ga->SetColor(&colour.GetUINTColor(), ga);
        if ((parts & lookHighlight) && look.highlight)
          ga->SetAsHighlighted(5, 0, &glow.GetUINTColor(), 1, 1,
                               MESH_EFFECT_PRIORITY_SHIELD_SPELL_SPECIAL_OVERRIDE, ga);
        if (parts & lookScale)
          ga->SetScale(look.scale);
      });
}

} // namespace ThingActions
