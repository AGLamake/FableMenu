#include "MenuCommon.h"
#include "../../fable/GameAccess.h"
#include "../DefTable.h"
#include "../NpcWeapons.h"
#include "../HeroHands.h"
#include "../MapMarks.h"
#include "../ThingTransform.h"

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

// Experience of a creature: whether it leaves orbs and an orb on request
static void DrawExperienceOrbs(CThing *creature) {
  CPlayer *plr = Game::MainPlayer();
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  if (!script || !plr || creature == plr->GetCharacterThing())
    return;
  if (CThing::CanSetExperienceOrbs()) {
    bool leaves = creature->LeavesExperienceOrbs();
    if (ImGui::Checkbox(GetLang().ReadString("CrtData", "cd_orbs", "Leaves experience orbs").c_str(), &leaves))
      WorldActions::QueueOnThing(creature, [leaves](CWorld *, CThing *creature) {
        creature->SetLeavesExperienceOrbs(leaves);
      });
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("CrtData", "cd_orbs_help",
        "Whether this one scatters experience orbs when the hero kills it. Kinds worth no experience leave none either way; the setting is lost when the creature is loaded again.").c_str());
  }
  static int experience = 100;
  ImGui::PushItemWidth(120);
  ImGui::InputInt(GetLang().ReadString("CrtData", "cd_orb_value", "Experience in the orb").c_str(), &experience, 100, 1000);
  ImGui::PopItemWidth();
  experience = (std::max)(1, (std::min)(experience, 1000000));
  if (creature->GetPosition() &&
      ImGui::Button(GetLang().ReadString("CrtData", "cd_orb_create", "Create an orb here").c_str())) {
    const int amount = experience;
    WorldActions::QueueOnThing(creature, [amount](CWorld *wrld, CThing *creature) {
      CGameScriptInterface *script = wrld->GetScriptInterface();
      const CVector *position = creature->GetPosition();
      if (script && position)
        script->CreateExperienceOrb(*position, amount);
    });
  }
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
  if (ImGui::BeginCombo(
          "##deed", GetLang()
                        .ReadString("Opinion", opinionDeeds[deedIndex].key,
                                    opinionDeeds[deedIndex].name)
                        .c_str())) {
    for (int n = 0; n < IM_ARRAYSIZE(opinionDeeds); n++) {
      bool isSelected = deedIndex == n;
      if (ImGui::Selectable(GetLang()
                                .ReadString("Opinion", opinionDeeds[n].key,
                                            opinionDeeds[n].name)
                                .c_str(),
                            isSelected))
        deedIndex = n;
      if (isSelected)
        ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }
  ImGui::PopItemWidth();
  if (ImGui::Button(GetLang()
                        .ReadString("Opinion", "op_do_deed", "Do Deed")
                        .c_str())) {
    const EOpinionDeedType deed = opinionDeeds[deedIndex].type;
    WorldActions::QueueOnThing(creature, [deed](CWorld *wrld, CThing *creature) {
      CPlayer *plr = Game::MainPlayer();
      CThing *hero = plr ? plr->GetCharacterThing() : nullptr;
      CGameScriptInterface *script = wrld->GetScriptInterface();
      if (hero && script)
        script->EntityPostOpinionDeedToRecipient(hero, deed, creature);
    });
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

  CRGBAFloat acolor(appearanceColor.x, appearanceColor.y, appearanceColor.z,
                    appearanceColor.w);
  CRGBAFloat hcolor(highlightColor.x, highlightColor.y, highlightColor.z,
                    highlightColor.w);

  static float scale = 1.0f;

  ImGui::InputFloat(
      GetLang().ReadString("Appearance", "ap_scale", "Scale").c_str(), &scale);

  if (ImGui::Button(
          GetLang()
              .ReadString("Appearance", "ap_btn_update", "Update##Appearance")
              .c_str(),
          {-FLT_MIN, 0})) {
    QueueOnTC<CTCGraphicAppearance>(
        thing, TCI_GRAPHIC_APPEARANCE_NEW,
        [acolor, hcolor, alpha = alpha, scale = scale, highlight = highlight](CTCGraphicAppearance *ga) mutable {
          ga->SetAlpha(alpha);
          ga->SetColor(&acolor.GetUINTColor(), ga);

          if (highlight)
            ga->SetAsHighlighted(5, 0, &hcolor.GetUINTColor(), 1, 1,
                                 MESH_EFFECT_PRIORITY_SHIELD_SPELL_SPECIAL_OVERRIDE,
                                 ga);

          ga->SetScale(scale);
        });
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

struct AnimationName {
  int id;
  std::string name;
};

static const std::vector<AnimationName> &AnimationNames() {
  static std::vector<AnimationName> names;
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    generation = dictionaryGeneration;
    names.clear();
    for (const auto &pair : creature_animations_dir) {
      int id = 0;
      if (EntryId(pair.first, id))
        names.push_back({id, pair.second.translate});
    }
  }
  return names;
}

void DrawAnimationCollapse(CThing *thing) {
  static char animInputName[gameNameSize] = {};
  static bool useInput;
  static int selectedAnimation;
  static bool stayOnLastFrame;
  static bool useMovement;
  static bool addAsQueuedAction;
  static bool waitForAnimToFinish;
  static bool usePhysics;
  static bool allowLooking;
  static bool looping;
  static int numLoops;
  static int animPriority;

  if (!DeveloperMode())
    useInput = false;

  ImGui::Separator();
  ImGui::Text(
      "%s", GetLang().ReadString("Animation", "anim_text", "Animations").c_str());
  ImGui::Separator();
  if (!useInput) {
    const std::string *selectedName =
        TranslationOf(creature_animations_dir, std::to_string(selectedAnimation));
    if (ImGui::BeginCombo("##animations", selectedName ? selectedName->c_str() : "")) {
      for (const AnimationName &animation : AnimationNames()) {
        bool isSelected = (selectedAnimation == animation.id);

        if (ImGui::Selectable(animation.name.c_str(), isSelected)) {
          selectedAnimation = animation.id;
        }

        if (isSelected) {
          ImGui::SetItemDefaultFocus();
        }
      }
      ImGui::EndCombo();
    }
  } else {
    ImGui::InputText("##anim", animInputName, sizeof(animInputName));
  }
  ImGui::SameLine();
  ImGui::Text(
      "%s", GetLang().ReadString("Animation", "anim_name", "Animation Name").c_str());
  ImGui::SameLine();
  ShowHelpMarker(GetLang().ReadString("Animation", "anim_options_help",
      "Select an animation or enter its internal name. Looping repeats it; movement and physics options control how it plays. Priority affects action ordering. An unsuitable animation may interrupt behavior.").c_str());
  if (DeveloperMode()) {
    ImGui::Checkbox(
        GetLang()
            .ReadString("Animation", "anim_manual_input", "Manual Input##anim")
            .c_str(),
        &useInput);
    ImGui::SameLine();
  }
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

    std::string animationName;
    if (!useInput) {
      animationName =
          getById(creature_animations_dir, selectedAnimation).second.original;
    } else {
      animationName = animInputName;
    }

    Notifications->SetNotificationTime(2500);
    Notifications->PushNotification("%s", animationName.c_str());
    QueueOnTC<CTCScriptedControl>(
        thing, TCI_SCRIPTED_CONTROL,
        [animationName, lastFrame = stayOnLastFrame, loop = looping, loops = numLoops,
         movement = useMovement, priority = animPriority, wait = waitForAnimToFinish,
         physics = usePhysics, look = allowLooking](CTCScriptedControl *scriptControl) {
          CTCScriptedControl::CActionBase *animation =
              (CTCScriptedControl::CActionBase *)GameMalloc(GameSize::PlayAnimation);
          if (!animation)
            return;
          CCharString name((char *)animationName.c_str());
          new (animation) CActionPlayAnimation(
              animation, &name, lastFrame, loop, loops, movement,
              priority, 0, wait, physics, false, look);
          scriptControl->AddAction(animation);
        });
  }
}

// The weapon leaves the hand a while after the action starts, so the patch stays
// for this many world updates and is then taken back
static int dropUpdates = 0;

void UpdateDropPatch() {
  if (dropUpdates > 0 && --dropUpdates == 0)
    CodePatches::Set(CodePatches::DropSheathed, false);
}

static void DrawDropCarried(CThing *thing, bool destroyDropped) {
  PatchGuard guard(CodePatches::DropSheathed);
  if (ImGui::Button(
          GetLang()
              .ReadString("Actions", "act_drop_carried", "Drop Carried")
              .c_str())) {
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
  ImGui::BeginDisabled(!writable);
  moved |= ImGui::InputFloat3(
      GetLang().ReadString("Physics", "phys_position", "Position").c_str(),
      &state.position.X);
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
      CTCBuyableHouse *buyableHouse =
          (CTCBuyableHouse *)object->GetTC(TCI_BUYABLE_HOUSE);

      ImGui::Separator();
      ImGui::Text(
          "%s", GetLang().ReadString("ObjData", "od_object", "Object").c_str());
      ImGui::Separator();

      const std::string limboWarning = GetLang().ReadString(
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
      if (object->HasTC(TCI_STOCK_ITEM) ||
          object->HasTC(TCI_HERO_RECEIVE_ITEMS)) {
        if (ImGui::Button(GetLang()
                              .ReadString("ObjData", "od_add_inventory",
                                          "Add To Inventory")
                              .c_str())) {
          WorldActions::QueueOnThing(object, [](CWorld *, CThing *object) {
            CThing *playerCharacter = Game::Hero();
            if (!playerCharacter || (reinterpret_cast<unsigned char *>(object)[0x91] & 1))
              return;
            CCreatureAction_AddRealObjectToInventory *addToInventory =
                (CCreatureAction_AddRealObjectToInventory *)GameMalloc(GameSize::CreatureAction);
            if (!addToInventory)
              return;
            new (addToInventory) CCreatureAction_AddRealObjectToInventory(
                addToInventory, playerCharacter, object);
            playerCharacter->SetCurrentAction((CTCBase *)addToInventory);
          });
        }
      }
      if (!buyableHouse) {
        // some things have no physics, or one that cannot be moved
        ImGui::BeginDisabled(!ThingTransform::CanWrite(object));
        if (ImGui::Button(GetLang()
                              .ReadString("ObjData", "od_teleport_to_player",
                                          "Teleport To Player Position")
                              .c_str())) {
          CPlayer *plr = Game::MainPlayer();
          CThing *playerCharacter = plr ? plr->GetCharacterThing() : nullptr;
          ThingTransform::State state;
          if (ThingTransform::Read(object, state) && ReadPosition(playerCharacter, state.position)) {
            ThingTransform::Write(object, state);
          }
        }
        ImGui::EndDisabled();
      }
      ImGui::SameLine();
      if (ImGui::Button(GetLang()
                            .ReadString("ObjData", "od_teleport_player_to",
                                        "Teleport Player to position")
                            .c_str())) {

        CThing *t = Game::Hero();
        CVector position;
        if (t && t->GetPosition() && ReadPosition(object, position))
          *t->GetPosition() = position;
      }
      DrawMapMark(object);
      DrawContainer(object);
      if (buyableHouse) {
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

        const std::string houseWarning = GetLang().ReadString(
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
        ImGui::SameLine();
        if (ConfirmButton(GetLang()
                              .ReadString("ObjData", "od_set_owned",
                                          "Set Owned By Player")
                              .c_str(),
                          houseWarning.c_str())) {
          QueueOnTC<CTCBuyableHouse>(object, TCI_BUYABLE_HOUSE,
                                     [](CTCBuyableHouse *house) { house->SetOwnedByPlayer(true); });
        }
      }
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

static int ListIndex(const char *const *list, int count, const std::string &name) {
  for (int i = 0; i < count; ++i) {
    if (name == list[i])
      return i;
  }
  return -1;
}

static const std::string &DisplayName(const std::map<std::string, Translation> &map,
                                      const std::string &name) {
  const std::string *translated = TranslationOf(map, name);
  return translated ? *translated : name;
}

// the same, or unknown for something without a name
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
      ImGui::Separator();
      ImGui::Text("%s", GetLang().ReadString("CrtData", "cd_data", "Data").c_str());
      ImGui::Separator();

      if (LimitedFloat(
              GetLang().ReadString("CrtData", "cd_health", "Health").c_str(),
              &creature->m_fHealth, 1.0f, InputLimits::maxHealth)) {
        if (creature->m_fHealth > creature->m_fMaxHealth)
          creature->m_fMaxHealth = creature->m_fHealth;
      }
      if (ConfirmButton(
              GetLang().ReadString("CrtData", "cd_kill", "Kill").c_str(),
              GetLang()
                  .ReadString("Confirm", "confirm_kill",
                              "Killing characters can break quests and your "
                              "savegame. Continue?")
                  .c_str())) {
        WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { creature->Kill(true); });
        *isOpen = false;
      }
      ImGui::SameLine();
      if (ImGui::Button(GetLang()
                            .ReadString("CrtData", "cd_teleport_to_player",
                                        "Teleport To Player Position")
                            .c_str())) {
        CTCPhysicsStandard *creaturePhysics =
            (CTCPhysicsStandard *)creature->GetTC(TCI_PHYSICS);
        CThing *playerCharacter = Game::Hero();
        CVector position;
        if (creaturePhysics && ReadPosition(playerCharacter, position))
          creaturePhysics->SetPosition(&position);
      }
      ImGui::SameLine();
      if (ImGui::Button(GetLang()
                            .ReadString("CrtData", "cd_teleport_player_to",
                                        "Teleport Player to position")
                            .c_str())) {

        CThing *t = Game::Hero();
        CVector position;
        if (t && t->GetPosition() && ReadPosition(creature, position))
          *t->GetPosition() = position;
      }
      if (ImGui::Button(
              GetLang()
                  .ReadString("Actions", "act_finish_action", "Finish Current Action")
                  .append("##CreatureFinish")
                  .c_str())) {
        WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
          creature->FinishCurrentAction();
          creature->ClearQueuedActions();
        });
      }
      DrawMapMark(creature);
      ImGui::Separator();
      ImGui::Text("%s", GetLang()
                      .ReadString("CrtData", "cd_limbo", "Limbo")
                      .c_str());
      ImGui::Separator();
      const std::string limboWarning = GetLang().ReadString(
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
        DrawExperienceOrbs(creature);
        ImGui::Separator();
        ImGui::Text(
            "%s", GetLang().ReadString("CrtData", "cd_brain", "Brain").c_str());
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("CrtData", "cd_brain_help",
            "Changes the creature's behavior definition. An unsuitable definition can disrupt its reactions or scripts; save before experimenting.").c_str());
        ImGui::Separator();
        int &brainID = window.brainID;

        const std::string unknown =
            GetLang().ReadString("CrtData", "cd_unknown", "Unknown");

        const void *brainDef = CreatureBrainDef(creature);
        if (brainDef != window.brainDef) {
          window.brainDef = brainDef;
          window.brainName = DefName(brainDef);
          brainID = ListIndex(szBrainNames, IM_ARRAYSIZE(szBrainNames),
                              window.brainName);
        }

        static ListNames brainList;
        const std::vector<std::string> &brainNames =
            brainList.Get(IM_ARRAYSIZE(szBrainNames),
                          [](int i) -> std::string { return DisplayName(brain_dir, szBrainNames[i]); });
        const std::string &brainShown =
            brainID < 0 ? ShownName(brain_dir, window.brainName, unknown) : brainNames[brainID];

        if (ImGui::BeginCombo("##CreatureBrain", brainShown.c_str())) {
          for (int i = 0; i < IM_ARRAYSIZE(szBrainNames); i++) {
            bool isSelected = (brainID == i);

            if (ImGui::Selectable(brainNames[i].c_str(), isSelected)) {
              brainID = i;
            }

            if (isSelected) {
              ImGui::SetItemDefaultFocus();
            }
          }
          ImGui::EndCombo();
        }

        ImGui::SameLine();
        ImGui::Text("%s", GetLang()
                        .ReadString("CrtData", "cd_brain_name", "Brain Name")
                        .c_str());

        ImGui::BeginDisabled(brainID < 0);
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
        if (setBrainPressed) {
          const char *brain = szBrainNames[brainID];
          WorldActions::QueueOnThing(creature, [brain](CWorld *, CThing *creature) {
            if (SetBrain(creature, brain))
              LogInfo("Brain %s set, the creature now has %s", brain,
                      DefName(CreatureBrainDef(creature)).c_str());
          });
        }
        ImGui::EndDisabled();

        ImGui::Separator();
        ImGui::Text(
            "%s", GetLang().ReadString("CrtData", "cd_combat", "Combat").c_str());
        ImGui::SameLine();
        ShowHelpMarker(GetLang().ReadString("CrtData", "cd_combat_help",
            "Selects the creature's combat definition. An incompatible choice can produce unexpected combat behavior.").c_str());
        ImGui::Separator();

        int &attackStyleID = window.attackStyleID;

        CTCCombat *combatTC = (CTCCombat *)creature->GetTC(TCI_COMBAT);
        const void *combatDef = combatTC ? combatTC->GetCombatTypeDef() : nullptr;
        if (combatDef != window.combatDef) {
          window.combatDef = combatDef;
          window.combatName = DefName(combatDef);
          attackStyleID = ListIndex(szAttackStyleNames,
              IM_ARRAYSIZE(szAttackStyleNames), window.combatName);
        }

        static ListNames styleList;
        const std::vector<std::string> &styleNames =
            styleList.Get(IM_ARRAYSIZE(szAttackStyleNames),
                          [](int i) -> std::string { return DisplayName(attack_dir, szAttackStyleNames[i]); });
        const std::string &styleShown = attackStyleID < 0
            ? ShownName(attack_dir, window.combatName, unknown) : styleNames[attackStyleID];

        if (ImGui::BeginCombo("##CreatureAttackStyle", styleShown.c_str())) {
          for (int i = 0; i < IM_ARRAYSIZE(szAttackStyleNames); i++) {
            bool isSelected = (attackStyleID == i);

            if (ImGui::Selectable(styleNames[i].c_str(), isSelected)) {
              attackStyleID = i;
            }

            if (isSelected) {
              ImGui::SetItemDefaultFocus();
            }
          }
          ImGui::EndCombo();
        }

        ImGui::SameLine();
        ImGui::Text("%s", GetLang()
                        .ReadString("CrtData", "cd_combat_name", "Combat Name")
                        .c_str());

        ImGui::BeginDisabled(attackStyleID < 0);
        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_set_combat", "Set Combat")
                    .c_str(),
                {-FLT_MIN, 0})) {
          const char *style = szAttackStyleNames[attackStyleID];
          QueueOnTC<CTCCombat>(creature, TCI_COMBAT, [style](CTCCombat *combat) {
            CGameDefinitionManager *defManager =
                CGameDefinitionManager::GetDefinitionManager();
            CCharString combatName((char *)style);

            int combatType = 0;
            if (defManager)
              defManager->GetBrainDef(&combatName, &combatType);
            if (!combatType) {
              LogWarning("The game has no combat style %s", style);
              return;
            }
            combat->SetCombatType(&combatType);
          });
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

          static ListNames factionList;
          const std::vector<std::string> &factionNames =
              factionList.Get(IM_ARRAYSIZE(szFactions),
                              [](int i) -> std::string { return DisplayName(factions_dir, szFactions[i]); });

          if (ImGui::BeginCombo("##CreatureFaction",
                                factionID < 0 ? unknown.c_str() : factionNames[factionID].c_str())) {
            for (int i = 0; i < IM_ARRAYSIZE(szFactions); i++) {
              bool isSelected = (factionID == i);

              if (ImGui::Selectable(factionNames[i].c_str(), isSelected)) {
                factionID = i;
              }

              if (isSelected) {
                ImGui::SetItemDefaultFocus();
              }
            }
            ImGui::EndCombo();
          }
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
            const char *newFaction = szFactions[factionID];
            QueueOnTC<CTCEnemy>(creature, TCI_ENEMY, [newFaction](CTCEnemy *enemy) {
              CCharString factionName((char *)newFaction);
              enemy->SetFaction(&factionName);
            });
          }
          ImGui::EndDisabled();
        }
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

        if (ImGui::BeginCombo(
                GetLang()
                    .ReadString("CrtData", "cd_mode_name", "Mode Name")
                    .c_str(),
                modeNames[creatureModeID].c_str())) {
          for (int n = 0; n < IM_ARRAYSIZE(szCreatureModeNames); n++) {
            bool is_selected = (creatureModeID == n);
            if (ImGui::Selectable(modeNames[n].c_str(), is_selected))
              creatureModeID = n;
            if (is_selected)
              ImGui::SetItemDefaultFocus();
          }
          ImGui::EndCombo();
        }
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
          QueueOnTC<CTCCreatureModeManager>(
              creature, TCI_ENTITY_MODE_MANAGER, [](CTCCreatureModeManager *modes) {
                for (int n = 0; n < IM_ARRAYSIZE(szCreatureModeNames); n++) {
                  if (modes->IsModeActive((NCreatureMode::EMode)n))
                    modes->RemoveMode((NCreatureMode::EMode)n);
                }
                modes->SetupDefaultMode();
              });
        }
        ImGui::EndDisabled();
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

        static const char *szCarrySlots[] = {"CARRY_SLOT_RIGHT_HAND", "CARRY_SLOT_LEFT_HAND",
                                             "CARRY_SLOT_PRIMARY_SHEATHE",
                                             "CARRY_SLOT_SECONDARY_SHEATHE"};
        const std::string slotLabels[] = {
            GetLang().ReadString("CrtData", "cd_right_hand", "Right Hand"),
            GetLang().ReadString("CrtData", "cd_left_hand", "Left Hand"),
            GetLang().ReadString("CrtData", "cd_sheathe_first", "On the back (1)"),
            GetLang().ReadString("CrtData", "cd_sheathe_second", "On the back (2)")};
        CGameDefinitionManager *defs = CGameDefinitionManager::GetDefinitionManager();
        static int carrySlots[4] = {-1, -1, -1, -1};
        if (defs && carrySlots[3] < 0) {
          for (int slot = 0; slot < 4; ++slot) {
            CCharString slotName((char *)szCarrySlots[slot]);
            carrySlots[slot] = defs->GetDefGlobalIndexFromName(&slotName);
          }
        }
        for (int hand = 0; hand < 4; ++hand) {
          const std::string &label = slotLabels[hand];
          std::string itemName = GetLang().ReadString("CrtData", "cd_slot_unavailable", "Unavailable");
          if (defs) {
            int slot = carrySlots[hand];
            if (slot >= 0) {
              CThing *item = carry->GetThingInCarrySlot(slot);
              if (!item) {
                itemName = GetLang().ReadString("CrtData", "cd_slot_empty", "Empty");
              } else {
                CDefString name;
                CallMethod<0x4C7CC0, CThing *, CDefString *>(item, &name);
                CCharString buffer;
                CDefString::GetString(&buffer, name.tablePos);
                const char *internal = buffer.unk ? buffer.GetStringData() : nullptr;
                if (internal && *internal) {
                  const std::string *translated = TranslationOf(weapons_dir, internal);
                  if (!translated) translated = TranslationOf(object_dir, internal);
                  itemName = translated ? *translated : internal;
                }
              }
            }
          }
          ImGui::Text("%s: %s", label.c_str(), itemName.c_str());
        }

        ImGui::TextUnformatted(GetLang().ReadString("CrtData", "cd_add_weapon_choice", "Item to add").c_str());

        // weapons first, then the things the hero can hold
        const int numWeapons = IM_ARRAYSIZE(szCreatureWeapons);
        static ListNames choiceList;
        const std::vector<std::string> &choiceNames =
            choiceList.Get(numWeapons + HeroHands::numItems, [numWeapons](int i) -> std::string {
              if (i < numWeapons) {
                const auto found = weapons_dir.find(std::to_string(i));
                return found == weapons_dir.end() ? szCreatureWeapons[i] : found->second.translate;
              }
              const HeroHands::Item &item = HeroHands::items[i - numWeapons];
              const std::string *found = TranslationOf(object_dir, item.object);
              return found ? *found : item.name;
            });

        if (ImGui::BeginCombo("##WeaponType", choiceNames[selectedWeaponID].c_str())) {
          for (int i = 0; i < numWeapons + HeroHands::numItems; i++) {
            if (i == numWeapons)
              ImGui::SeparatorText(GetLang().ReadString("CrtData", "cd_other_things", "Other things").c_str());
            bool isSelected = (selectedWeaponID == i);

            ImGui::PushID(i);
            if (ImGui::Selectable(choiceNames[i].c_str(), isSelected)) {
              selectedWeaponID = i;
            }
            ImGui::PopID();

            if (isSelected) {
              ImGui::SetItemDefaultFocus();
            }
          }
          ImGui::EndCombo();
        }
        const bool plainThing = selectedWeaponID >= numWeapons;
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
        ImGui::RadioButton(slotLabels[2].c_str(), &selectedCarrySlot, 3);
        ImGui::SameLine();
        ImGui::RadioButton(slotLabels[3].c_str(), &selectedCarrySlot, 4);
        ImGui::EndDisabled();
        // 2 is both hands, the sheathes come after it
        const int carrySlot = selectedCarrySlot < 2 ? selectedCarrySlot : selectedCarrySlot - 1;

        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_add_thing", "Add Thing")
                    .c_str())) {
          const char *weapon = plainThing ? HeroHands::items[selectedWeaponID - numWeapons].object
                                          : szCreatureWeapons[selectedWeaponID];
          const char *slotName = szCarrySlots[carrySlot];
          const bool bothHands = selectedCarrySlot == 2;
          const int index = carrySlots[carrySlot];
          WorldActions::QueueOnThing(creature, [weapon, slotName, bothHands, index](CWorld *, CThing *creature) {
            CTCCarrying *carry = (CTCCarrying *)creature->GetTC(TCI_CARRYING);
            if (!carry)
              return;
            CGameDefinitionManager *defManager = CGameDefinitionManager::GetDefinitionManager();
            CCharString thingName((char *)weapon);
            int thingIndex = defManager ? defManager->GetDefGlobalIndexFromName(&thingName) : -1;
            CThing *thing = thingIndex > 0
                ? CreateThing(thingIndex, creature->GetPosition(), 0, 0, 0, (char *)"obj")
                : nullptr;

            if (!thing) {
              LogWarning("Unable to create %s for a creature", weapon);
            } else if (!bothHands && index < 0) {
              LogWarning("Carry slot %s not found", slotName);
              thing->Kill(0);
            } else if (!bothHands) {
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
        ImGui::SameLine();
        if (ImGui::Button(
                GetLang()
                    .ReadString("CrtData", "cd_remove_thing", "Remove Thing")
                    .c_str())) {
          if (selectedCarrySlot != 2 && carrySlots[carrySlot] >= 0) {
            const int index = carrySlots[carrySlot];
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
        }
        if (!plainThing)
          DrawCombatWeapons(creature, szCreatureWeapons[selectedWeaponID]);
        }
      }

      if (!hasCarryngTC) {
        ImGui::EndDisabled();
      }

      if (ImGui::CollapsingHeader(
              GetLang().ReadString("CrtData", "cd_wife", "Wife").c_str())) {
        CTCWife *wife = (CTCWife *)creature->GetTC(TCI_WIFE);

        if (ImGui::Button(GetLang()
                              .ReadString("CrtData", "cd_set_marryable",
                                          "Set As Marryable")
                              .c_str(),
                          {-FLT_MIN, 0})) {
          WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
            if (creature->HasTC(TCI_WIFE))
              return;
            CCharString tcName((char *)"CTCWife");
            creature->AddTC(&tcName, 0, 0);
          });
        }

        if (!wife) {
          ImGui::BeginDisabled();
        }

        if (ImGui::Button(
                GetLang().ReadString("CrtData", "cd_marry", "Marry").c_str(),
                {-FLT_MIN, 0})) {
          QueueOnTC<CTCWife>(creature, TCI_WIFE, [](CTCWife *wife) { wife->Marry(0); });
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
      if (ImGui::CollapsingHeader(
              GetLang()
                  .ReadString("Appearance", "ap_text", "Appearance")
                  .c_str())) {
        DrawCharacterModels(creature, false);
        if (DeveloperMode())
          DrawEyeModels(creature, false);
        DrawCustomModel(creature, window.customModelId, false);
        DrawAppearanceCollapse(creature);
      }
      ImGui::End();
    }
  }
}
