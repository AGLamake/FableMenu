#include "CardViews.h"
#include "CardRows.h"
#include "FunctionRegistry.h"
#include "Rows.h"
#include "Strings.h"
#include "MenuFunction.h"
#include "../menu/SearchList.h"
#include "../menu/DefNames.h"
#include "../Bodyguards.h"
#include "../CreatureGoals.h"
#include "../CreatureOrders.h"
#include "../Doings.h"
#include "../DoorLocks.h"
#include "../DeathExperience.h"
#include "../FreeCamera.h"
#include "../HeroOpinion.h"
#include "../MapMarks.h"
#include "../NpcGroups.h"
#include "../NpcNames.h"
#include "../NpcWeapons.h"
#include "../Possession.h"
#include "../ThingTransform.h"
#include "../menu/MakeParts.h"

using CardViews::State;

namespace {

const std::string &T(const char *key) { return NewMenuText("NewMenu", key); }
// the hint of card_x is kept as card_x_hint
const std::string &H(const std::string &key) { return NewMenuText("NewMenu", key + "_hint"); }

bool Button(const char *key, ButtonLook look = ButtonLook::Plain) {
  return CardRows::Button(T(key), look, H(key));
}

bool SwitchLine(const char *key, bool *on) { return CardRows::SwitchLine(T(key), H(key), on); }

// a list with a search field as a row
bool Select(const char *key, const std::string &preview, const std::function<void(SearchRows &)> &fill,
            int current, SearchPick &pick, bool manual = false) {
  const std::string &name = T(key);
  CardRows::Row(name, ImGui::GetFontSize() * 12.0f);
  ImGui::PushID(key);
  const bool picked = SearchCombo("##v", preview, fill, current, pick, manual);
  ImGui::PopID();
  CardRows::EndRow(name, H(key));
  return picked;
}

void TeleportToHero(CThing *thing) {
  CVector position;
  if (ReadPosition(Game::Hero(), position))
    QueueMove(thing, position);
}

void TeleportHeroTo(CThing *thing) {
  CVector position;
  if (ReadPosition(thing, position))
    QueueMove(Game::Hero(), position);
}

void Marks(CThing *thing) {
  bool pinned = MapMarks::Pinned(thing);
  if (SwitchLine("card_mark", &pinned))
    MapMarks::Pin(thing, pinned);
  if (SwitchLine("card_mark_all", &SettingsMgr->bMarkSelected))
    SettingsMgr->SaveMarkSelected();
}

// hide or show, with the question in front of both
void HideButton(CThing *thing) {
  const bool hidden = thing->IsInLimbo();
  if (Button(hidden ? "card_show" : "card_hide"))
    CardRows::Ask("limbo");
}

void HideQuestion(CThing *thing) {
  const bool hidden = thing->IsInLimbo();
  CardRows::Confirm("limbo", T("card_hide_sure"), T(hidden ? "card_show" : "card_hide"), [thing, hidden] {
    WorldActions::QueueOnThing(thing, [hidden](CWorld *, CThing *thing) { thing->SetInLimbo(hidden ? 0 : 1); });
  });
}

void Bodyguard(CThing *creature) {
  if (!Bodyguards::Can(creature))
    return;
  const auto add = [creature] {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { Bodyguards::Add(creature); });
  };
  const bool risky = creature->IsChild() || Bodyguards::HasScript(creature);
  CardRows::NewLine();
  if (Bodyguards::Is(creature)) {
    if (Button("card_guard_dismiss"))
      WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { Bodyguards::Dismiss(creature); });
  } else if (Button("card_guard")) {
    if (risky)
      CardRows::Ask("guard");
    else
      add();
  }
  CardRows::NewLine();
  CardRows::Confirm("guard", T(creature->IsChild() ? "card_guard_child" : "card_guard_quest"), T("card_do"), add);
}

void Control(CThing *creature) {
  const auto take = [creature] {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
      Possession::Take(creature);
      // the keys are for the creature from here on
      if (Possession::Active())
        GetMenu().m_bIsActive = false;
    });
  };
  if (Possession::Is(creature)) {
    if (Button("card_control_release"))
      WorldActions::Queue([](CWorld *) { Possession::Release(); });
  } else if (Possession::Can(creature) && Button("card_control")) {
    if (Bodyguards::HasScript(creature))
      CardRows::Ask("control");
    else
      take();
  }
  CardRows::NewLine();
  CardRows::Confirm("control", T("card_control_quest"), T("card_do"), take);
}

// the name over the NPC while the hero points at it
void NpcName(State &state) {
  CThing *creature = state.thing;
  if (creature == Game::Hero() || !NpcNames::Supported())
    return;
  CardRows::Heading(T("card_npc_name"));
  bool shown = !NpcNames::Hidden(creature);
  if (SwitchLine("card_npc_show", &shown))
    NpcNames::Set(creature, !shown, NpcNames::Own(creature));

  char (&text)[128] = state.npcName;
  if (state.named != creature) {
    state.named = creature;
    strncpy_s(text, NpcNames::Own(creature).c_str(), _TRUNCATE);
  }
  const std::string &label = T("card_npc_own");
  CardRows::Row(label, ImGui::GetFontSize() * 12.0f);
  ImGui::InputTextWithHint("##npcname", T("card_npc_own_empty").c_str(), text, sizeof(text));
  if (ImGui::IsItemDeactivatedAfterEdit())
    NpcNames::Set(creature, !shown, text);
  CardRows::EndRow(label, H("card_npc_own"));
  if (NpcNames::Changed(creature) && Button("card_npc_reset")) {
    NpcNames::Reset(creature);
    text[0] = 0;
  }
  bool all = NpcNames::HideAll();
  if (SwitchLine("card_npc_hide_all", &all))
    NpcNames::SetHideAll(all);
}

// the groups of the player, with the settings of all their members
void Groups(State &state) {
  CThing *creature = state.thing;
  if (creature == Game::Hero())
    return;
  CardRows::Heading(T("card_group"));
  const std::vector<NpcGroupRule::Group> groups = NpcGroups::List();
  const int current = NpcGroups::GroupOf(creature);
  const NpcGroupRule::Group *mine = nullptr;
  for (const NpcGroupRule::Group &group : groups)
    if (group.id == current)
      mine = &group;

  SearchPick pick;
  if (Select("card_group_pick", mine ? mine->name : T("card_group_none"),
             [&groups](SearchRows &rows) {
               AddSearchRow(rows, 0, T("card_group_none"), "");
               for (const NpcGroupRule::Group &group : groups)
                 AddSearchRow(rows, group.id, group.name, group.name);
             },
             current, pick))
    NpcGroups::Assign(creature, pick.id);

  // a new group, the creature goes into it
  static char fresh[128];
  const std::string &newName = T("card_group_new");
  CardRows::Row(newName, ImGui::GetFontSize() * 12.0f);
  ImGui::InputTextWithHint("##groupnew", T("card_group_new_empty").c_str(), fresh, sizeof(fresh));
  CardRows::EndRow(newName, H("card_group_new"));
  if (fresh[0] && Button("card_group_create", ButtonLook::Primary)) {
    if (const int id = NpcGroups::Create(fresh)) {
      NpcGroups::Assign(creature, id);
      fresh[0] = 0;
    }
  }
  if (!mine)
    return;

  const int id = mine->id;
  // read again for another group, or when another card has changed it
  char (&title)[128] = state.title;
  char (&own)[128] = state.ownName;
  if (state.group != id || state.groupTitle != mine->name || state.groupOwn != mine->ownName) {
    state.group = id;
    state.groupTitle = mine->name;
    state.groupOwn = mine->ownName;
    strncpy_s(title, mine->name.c_str(), _TRUNCATE);
    strncpy_s(own, mine->ownName.c_str(), _TRUNCATE);
  }
  const std::string &titleName = T("card_group_title");
  CardRows::Row(titleName, ImGui::GetFontSize() * 12.0f);
  ImGui::InputText("##grouptitle", title, sizeof(title));
  if (ImGui::IsItemDeactivatedAfterEdit() && !NpcGroups::Rename(id, title))
    strncpy_s(title, mine->name.c_str(), _TRUNCATE);
  CardRows::EndRow(titleName, H("card_group_title"));

  if (DeathExperience::Supported()) {
    bool has = mine->xp >= 0;
    if (SwitchLine("card_group_xp", &has))
      NpcGroups::SetXp(id, has ? 100 : -1);
    if (has) {
      int amount = mine->xp;
      const std::string &amountName = T("card_group_xp_amount");
      CardRows::Row(amountName, ImGui::GetFontSize() * 6.0f);
      if (ImGui::InputInt("##groupxp", &amount, 0))
        NpcGroups::SetXp(id, (std::max)(0, (std::min)(amount, 1000000)));
      CardRows::EndRow(amountName, H("card_group_xp_amount"));
    }
  }
  if (NpcNames::Supported()) {
    bool shown = !mine->hideName;
    if (SwitchLine("card_group_show", &shown))
      NpcGroups::SetHideName(id, !shown);
    const std::string &ownName = T("card_group_own");
    CardRows::Row(ownName, ImGui::GetFontSize() * 12.0f);
    ImGui::InputTextWithHint("##groupown", T("card_npc_own_empty").c_str(), own, sizeof(own));
    if (ImGui::IsItemDeactivatedAfterEdit())
      NpcGroups::SetOwnName(id, own);
    CardRows::EndRow(ownName, H("card_group_own"));
  }

  if (Button("card_group_delete", ButtonLook::Danger))
    CardRows::Ask("group");
  CardRows::NewLine();
  CardRows::Confirm("group", T("card_group_delete_sure"), T("card_group_delete"), [id] { NpcGroups::Remove(id); });
}

void CreatureMain(State &state) {
  CThing *creature = state.thing;
  const std::string &health = T("card_health");
  CardRows::Row(health, ImGui::GetFontSize() * 6.0f);
  if (LimitedFloat("##health", &creature->m_fHealth, 1.0f, InputLimits::maxHealth) &&
      creature->m_fHealth > creature->m_fMaxHealth)
    creature->m_fMaxHealth = creature->m_fHealth;
  CardRows::EndRow(health, H("card_health"));

  ImGui::BeginDisabled(!ThingTransform::CanWrite(creature));
  if (Button("card_come", ButtonLook::Primary))
    TeleportToHero(creature);
  ImGui::EndDisabled();
  if (Button("card_go"))
    TeleportHeroTo(creature);

  Bodyguard(creature);
  Control(creature);

  HideButton(creature);
  if (Button("card_stop"))
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) {
      creature->FinishCurrentAction();
      creature->ClearQueuedActions();
    });
  if (Button("card_kill", ButtonLook::Danger))
    CardRows::Ask("kill");
  CardRows::NewLine();
  HideQuestion(creature);
  bool *open = &state.open;
  CardRows::Confirm("kill", T("card_kill_sure"), T("card_kill"), [creature, open] {
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { creature->Kill(true); });
    *open = false;
  });
  Marks(creature);
  NpcName(state);
  Groups(state);
}

// the same for every creature of this kind, kept between runs
static void KindXp(CThing *creature, int game) {
  const int chosen = DeathExperience::KindOverride(creature);
  int amount = chosen >= 0 ? chosen : game;
  const std::string &name = T("card_xp_kind");
  CardRows::Row(name, ImGui::GetFontSize() * 6.0f);
  if (ImGui::InputInt("##xpkind", &amount, 0))
    DeathExperience::SetKindOverride(creature, (std::max)(0, (std::min)(amount, 1000000)));
  if (ImGui::IsItemDeactivatedAfterEdit())
    DeathExperience::SaveKindOverride(creature);
  CardRows::EndRow(name, H("card_xp_kind"));
  if (chosen < 0)
    return;
  if (Button("card_xp_kind_reset")) {
    DeathExperience::SetKindOverride(creature, -1);
    DeathExperience::SaveKindOverride(creature);
  }
}

static void XpReset(CThing *creature) {
  if (DeathExperience::Changed(creature) && Button("card_xp_reset"))
    DeathExperience::Reset(creature);
}

void DeathXp(CThing *creature) {
  if (creature == Game::Hero() || !DeathExperience::Supported())
    return;
  int amount = DeathExperience::Amount(creature);
  const int kind = DeathExperience::KindAmount(creature);
  bool orbs = amount > 0;
  if (SwitchLine("card_orbs", &orbs))
    DeathExperience::Set(creature, orbs ? (kind > 0 ? kind : 100) : 0);
  XpReset(creature);
  if (amount <= 0)
    return;
  const std::string &name = T("card_xp");
  CardRows::Row(name, ImGui::GetFontSize() * 6.0f);
  if (ImGui::InputInt("##xp", &amount, 0))
    DeathExperience::Set(creature, (std::max)(0, (std::min)(amount, 1000000)));
  CardRows::EndRow(name, H("card_xp"));
  if (kind <= 0)
    return;
  const int values[] = {kind, kind * 2, kind * 10};
  const std::string labels[] = {T("card_xp_game"), "\xC3\x97" "2", "\xC3\x97" "10"};
  for (int i = 0; i < 3; ++i) {
    if (i)
      ImGui::SameLine();
    if (Chip(labels[i].c_str(), amount == values[i]))
      DeathExperience::Set(creature, (std::min)(values[i], 1000000));
  }
  KindXp(creature, kind);
}

float GoalDistance(CThing *a, CThing *b) {
  const CVector *from = a->GetPosition(), *to = b->GetPosition();
  if (!from || !to)
    return 0;
  const float x = from->X - to->X, y = from->Y - to->Y, z = from->Z - to->Z;
  return std::sqrt(x * x + y * y + z * z);
}

// what the character does and where it heads, and the same drawn in the world
void Goals(State &state) {
  CThing *creature = state.thing;
  CardRows::Heading(T("card_goals_block"));
  bool on = CreatureGoals::Watching(creature);
  if (SwitchLine("card_goals", &on))
    CreatureGoals::Watch(creature, on);
  if (!on)
    return;
  const CreatureGoals::Goals goals = CreatureGoals::Latest(creature);
  if (!goals.valid) {
    CardRows::Value(T("card_goals_activity"), T("card_goals_wait"), H("card_goals_activity"));
    return;
  }
  using CreatureGoals::Kind;
  auto shown = [](Kind kind, const std::string &core) {
    const std::string title = CreatureGoals::Title(kind, core);
    return title.empty() ? T("card_goals_nothing") : title;
  };
  CardRows::Value(T("card_goals_activity"), shown(Kind::Activity, goals.activity), H("card_goals_activity"));
  CardRows::Value(T("card_goals_action"), shown(Kind::Action, goals.action), H("card_goals_action"));
  CardRows::Value(T("card_goals_mode"), shown(Kind::Mode, goals.mode), H("card_goals_mode"));
  if (!goals.task.empty())
    CardRows::Value(T("card_goals_task"), CreatureGoals::Title(Kind::Activity, goals.task), H("card_goals_task"));
  CardRows::Value(T("card_goals_move"), goals.moving ? T("card_goals_walking") : T("card_goals_standing"),
                  H("card_goals_move"));
  std::string heading = T("card_goals_none");
  if (goals.hasDestination) {
    char text[96];
    snprintf(text, sizeof(text), "%.0f %.0f (%.0f m)", goals.destination[0], goals.destination[1], goals.distance);
    heading = text;
  }
  CardRows::Value(T("card_goals_goal"), heading, H("card_goals_goal"));
  if (CThing *hero = Game::Hero()) {
    char text[32];
    snprintf(text, sizeof(text), "%.0f m", GoalDistance(creature, hero));
    CardRows::Value(T("card_goals_hero"), text, H("card_goals_hero"));
  }
  char health[48];
  snprintf(health, sizeof(health), "%.0f / %.0f", creature->m_fHealth, creature->m_fMaxHealth);
  CardRows::Value(T("card_goals_health"), health, H("card_goals_health"));

  if (goals.groups.empty())
    return;
  if (CardRows::MoreButton(T("card_goals_groups"), state.groupsOpen, ButtonLook::Small, H("card_goals_groups")))
    state.groupsOpen = !state.groupsOpen;
  CardRows::NewLine();
  if (!state.groupsOpen)
    return;
  CardRows::Note(T("card_goals_groups_note"));
  // a short list of its own, one line for a doing: the mark, the name, the switch
  const float font = ImGui::GetFontSize();
  ImGui::BeginChild("##doings", ImVec2(0, font * 15.0f), true);
  ImDrawList *draw = ImGui::GetWindowDrawList();
  int row = 0;
  for (const CreatureGoals::Group &group : goals.groups) {
    // the priorities repeat, so the rows are told apart by their place
    ImGui::PushID(row++);
    const std::string name = CreatureGoals::Title(Kind::Activity, group.core);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float line = ImGui::GetFrameHeight();
    // green: this is what it does now; grey: switched off
    const ImU32 mark = group.active ? IM_COL32(90, 210, 120, 255)
                                    : group.enabled ? IM_COL32(150, 150, 160, 160) : IM_COL32(90, 90, 100, 90);
    draw->AddCircleFilled(ImVec2(at.x + font * 0.5f, at.y + line * 0.5f), font * 0.28f, mark);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + font * 1.3f);
    ImGui::AlignTextToFramePadding();
    if (group.enabled)
      ImGui::TextUnformatted(name.c_str());
    else
      ImGui::TextDisabled("%s", name.c_str());
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - SwitchWidth());
    bool on = group.enabled;
    if (Switch("##on", &on)) {
      const int key = group.key;
      const std::string core = group.core;
      if (on) {
        CreatureGoals::ShowGroupEnabled(creature, key, core, true);
        WorldActions::QueueOnThing(creature, [key, core](CWorld *, CThing *creature) {
          CreatureGoals::SetGroupEnabled(creature, key, core, true);
        });
      } else {
        state.groupKey = key;
        state.groupCore = core;
        CardRows::Ask("doing");
      }
    }
    CardRows::Hint(name, H("card_goals_group"));
    ImGui::PopID();
  }
  ImGui::EndChild();
  const int key = state.groupKey;
  const std::string core = state.groupCore;
  CardRows::Confirm("doing", T("card_goals_group_sure"), T("card_goals_group_off"), [creature, key, core] {
    CreatureGoals::ShowGroupEnabled(creature, key, core, false);
    WorldActions::QueueOnThing(creature, [key, core](CWorld *, CThing *creature) {
      CreatureGoals::SetGroupEnabled(creature, key, core, false);
    });
  });

  // the doings of the game this character can take up and has not got
  SearchPick pick;
  if (Select("card_goals_add", T("card_goals_add_pick"),
             [creature, &goals](SearchRows &rows) {
               for (const Doings::Doing &doing : Doings::all) {
                 const bool has = std::any_of(goals.groups.begin(), goals.groups.end(),
                                              [&doing](const CreatureGoals::Group &group) {
                                                return group.core == doing.core;
                                              });
                 if (!has && CreatureGoals::CanTakeUp(creature, doing.core))
                   AddSearchRow(rows, 0, CreatureGoals::Title(Kind::Activity, doing.core), doing.core);
               }
             },
             -1, pick)) {
    state.doing = pick.value;
    CardRows::Ask("newdoing");
  }
  const std::string doing = state.doing;
  CardRows::Confirm("newdoing", T("card_goals_add_sure"), T("card_goals_add_yes"), [creature, doing] {
    WorldActions::QueueOnThing(
        creature, [doing](CWorld *, CThing *creature) { CreatureGoals::AddGroup(creature, doing); });
  });
}

std::string DeedName(int deed) {
  const OrderRule::Deed &item = OrderRule::deeds[deed];
  return item.action ? CreatureGoals::Title(CreatureGoals::Kind::Action, item.action) : T(item.key);
}

std::string OrderState(const CreatureOrders::Status &status) {
  using OrderRule::End;
  using OrderRule::Stage;
  switch (status.stage) {
  case Stage::Settle:
    return T("card_order_settling");
  case Stage::Walk:
    return T("card_order_walking");
  case Stage::Act:
  case Stage::Hold:
    return DeedName(status.deed);
  default:
    break;
  }
  switch (status.end) {
  case End::Done:
    return T("card_order_done");
  case End::Failed:
    return T("card_order_failed");
  case End::Interrupted:
    return T("card_order_interrupted");
  case End::Taken:
    return T("card_order_taken");
  default:
    return T("card_order_none");
  }
}

// at once, or after a click on the ground when it has to go there
void GiveOrder(CThing *creature, const CreatureOrders::Order &order) {
  if (!order.go) {
    WorldActions::QueueOnThing(
        creature, [order](CWorld *, CThing *creature) { CreatureOrders::Give(creature, order); });
    return;
  }
  PickGround([creature, order](const CVector &at) {
    // it may have left the region while the point was looked for
    if (!RegionThing(creature, 1))
      return;
    CreatureOrders::Order there = order;
    there.to = at;
    WorldActions::QueueOnThing(
        creature, [there](CWorld *, CThing *creature) { CreatureOrders::Give(creature, there); });
  });
}

// sends the character to a point picked in the world and has it do something there
void Orders(State &state) {
  using OrderRule::Gait;
  CThing *creature = state.thing;
  if (!CreatureOrders::Can(creature))
    return;
  CardRows::Heading(T("card_order_block"));
  const CreatureOrders::Offer offer = CreatureOrders::Offered(creature);
  const CreatureOrders::Status status = CreatureOrders::Of(creature);
  // one the character has no animation for is not offered
  const auto offered = [&offer](int deed) { return (offer.deeds >> deed & 1) != 0; };
  if (offer.ready && !offered(state.orderDeed))
    state.orderDeed = 0;
  SearchPick pick;
  if (Select("card_order_deed", DeedName(state.orderDeed),
             [&offered](SearchRows &rows) {
               for (int i = 0; i < OrderRule::deedCount; ++i)
                 if (offered(i))
                   AddSearchRow(rows, i, DeedName(i));
             },
             state.orderDeed, pick))
    state.orderDeed = pick.id;
  const std::vector<std::string> gaits = {T("card_order_sneak"), T("card_order_walk"), T("card_order_run")};
  const std::string &gait = T("card_order_gait");
  CardRows::Row(gait, SegmentedWidth(gaits));
  Segmented("##gait", gaits, &state.orderGait);
  CardRows::EndRow(gait, H("card_order_gait"));
  SwitchLine("card_order_focused", &state.orderFocused);

  CreatureOrders::Order order;
  const Gait speeds[] = {OrderRule::sneak, OrderRule::walk, OrderRule::run};
  order.gait = speeds[state.orderGait];
  order.deed = state.orderDeed;
  order.focused = state.orderFocused;
  order.go = state.orderGo;
  const bool risky = offer.scripted || creature->HasTC(TCI_SHOP_KEEPER);
  const auto start = [&](bool go) {
    state.orderGo = order.go = go;
    if (risky)
      CardRows::Ask("order");
    else
      GiveOrder(creature, order);
  };
  const bool editor = FreeCamera::EditorMode();
  ImGui::BeginDisabled(!offer.ready || !editor);
  if (PickingGround()) {
    if (CardRows::Button(T("make_mouse_stop"), ButtonLook::Plain, std::string()))
      StopPickingGround();
  } else if (Button("card_order_place", ButtonLook::Primary)) {
    start(true);
  }
  ImGui::EndDisabled();
  // going nowhere and doing nothing is no order
  ImGui::BeginDisabled(!offer.ready || state.orderDeed == 0);
  if (Button("card_order_here"))
    start(false);
  ImGui::EndDisabled();
  if (status.stage != OrderRule::Stage::Over && Button("card_order_release"))
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { CreatureOrders::Release(creature); });
  CardRows::NewLine();
  if (!editor)
    CardRows::Note(T("card_order_editor"));
  else if (PickingGround())
    CardRows::Note(T("card_order_click"));
  CardRows::Confirm("order", T("card_order_sure"), T("card_do"),
                    [creature, order] { GiveOrder(creature, order); });
  CardRows::Value(T("card_order_state"), OrderState(status), H("card_order_state"));
}

void CreatureBehavior(State &state) {
  Goals(state);
  Orders(state);
  CardRows::Heading(T("card_behavior_block"));
  CThing *creature = state.thing;
  CWorld *world = Game::World();
  if (world && world->GetScriptInterface()) {
    bool killable = creature->CanBeKilled();
    if (SwitchLine("card_killable", &killable))
      WorldActions::QueueOnThing(creature, [killable](CWorld *wrld, CThing *creature) {
        if (CGameScriptInterface *script = wrld->GetScriptInterface())
          script->EntitySetAsKillable(creature, killable);
      });
  }
  if (HeroOpinion::CanFight(creature)) {
    bool enemy = HeroOpinion::IsEnemy(creature);
    if (SwitchLine("card_enemy", &enemy))
      WorldActions::QueueOnThing(creature,
                                 [enemy](CWorld *, CThing *creature) { HeroOpinion::SetEnemy(creature, enemy); });
  }

  const std::string &unknown = GetLang().ReadString("CrtData", "cd_unknown", "Unknown");
  SearchPick pick;
  if (creature->HasTC(TCI_ENEMY)) {
    const int faction = ThingActions::FactionOf(creature);
    if (Select("card_faction", faction < 0 ? unknown : ListName(factions_dir, szFactions[faction]),
               [](SearchRows &rows) {
                 for (int i = 0; i < IM_ARRAYSIZE(szFactions); ++i)
                   AddSearchRow(rows, i, ListName(factions_dir, szFactions[i]), szFactions[i]);
               },
               faction, pick))
      ThingActions::ChangeFaction(creature, pick.id);
  }

  const std::string brain = CreatureBrain(creature);
  // any other definition would crash the creature
  if (Select("card_brain", brain.empty() ? unknown : ListName(brain_dir, brain),
             [](SearchRows &rows) {
               for (const char *name : szBrainNames)
                 AddSearchRow(rows, 0, ListName(brain_dir, name), name);
             },
             -1, pick, true) &&
      pick.value.rfind("BRAIN_", 0) == 0) {
    // a fighting brain reads the creature's targeting component without checking it is there
    if (creature->HasTC(TCI_TARGETING)) {
      ThingActions::ChangeBrain(creature, pick.value);
    } else {
      state.brain = pick.value;
      CardRows::Ask("brain");
    }
  }
  const std::string chosen = state.brain;
  CardRows::Confirm("brain",
                    GetLang().ReadString("Confirm", "confirm_targeting",
                                         "This creature cannot target anyone. A fighting brain can crash the game. "
                                         "Continue?"),
                    T("card_do"), [creature, chosen] { ThingActions::ChangeBrain(creature, chosen); });

  const std::string style = ThingActions::CombatStyle(creature);
  if (Select("card_style", style.empty() ? unknown : ListName(attack_dir, style),
             [](SearchRows &rows) {
               for (const char *name : szAttackStyleNames)
                 AddSearchRow(rows, 0, ListName(attack_dir, name), name);
             },
             -1, pick, true) &&
      (pick.value.find("ATTACK_STYLE") != std::string::npos ||
       pick.value.find("COMBAT_TYPE") != std::string::npos))
    ThingActions::ChangeCombatStyle(creature, pick.value);

  DeathXp(creature);
}

void CreatureOpinion(State &state) {
  CThing *creature = state.thing;
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  if (!script || creature == Game::Hero() || !HeroOpinion::Has(creature)) {
    CardRows::Note(GetLang().ReadString("Opinion", "op_no_opinion", "This creature has no opinion of the hero."));
    return;
  }

  const int fixed = HeroOpinion::Fixed(creature);
  const std::string &game = T("card_feel_game");
  SearchPick pick;
  if (Select("card_feel", fixed ? ThingActions::AttitudeName(fixed) : game,
             [&game](SearchRows &rows) {
               AddSearchRow(rows, 0, game);
               for (int i = 1; i <= 12; ++i)
                 AddSearchRow(rows, i, ThingActions::AttitudeName(i));
             },
             fixed, pick)) {
    const int attitude = pick.id;
    WorldActions::QueueOnThing(creature, [attitude](CWorld *, CThing *creature) {
      HeroOpinion::Fix(creature, attitude);
    });
  }
  CardRows::Note(T("card_feel_now") + " " +
                 ThingActions::AttitudeName(script->EntityGetOpinionAttitudeToPlayer(creature)));

  CardRows::Heading(T("card_thinks"));
  static const char *const names[] = {"card_morality", "card_renown", "card_scariness", "card_agreeable",
                                      "card_attractive"};
  for (int i = 0; i < 5; ++i) {
    float value = state.dragged == i ? state.dragValue : HeroOpinion::Value(creature, i) * 100.0f;
    const bool changed = CardRows::Slider(T(names[i]), H("card_opinion"), &value, -100.0f, 100.0f, "%.0f");
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && changed) {
      state.dragged = i;
      state.dragValue = value;
    }
    if (changed)
      WorldActions::QueueOnThing(creature, [i, value](CWorld *, CThing *creature) {
        HeroOpinion::SetValue(creature, i, value / 100.0f);
      });
  }
  if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
    state.dragged = -1;
  if (Button("card_forget"))
    WorldActions::QueueOnThing(creature, [](CWorld *, CThing *creature) { HeroOpinion::Forget(creature); });

  CardRows::Heading(T("card_deed"));
  if (Select("card_deed_pick", ThingActions::DeedName(state.deed),
             [](SearchRows &rows) {
               for (int i = 0; i < ThingActions::DeedCount(); ++i)
                 AddSearchRow(rows, i, ThingActions::DeedName(i));
             },
             state.deed, pick))
    state.deed = pick.id;
  if (Button("card_deed_do"))
    ThingActions::DoDeed(creature, state.deed);
}

// the hand or bothHands, with a list of what can be put there
void Hand(CThing *creature, const char *key, int hand) {
  const bool both = hand == ThingActions::bothHands;
  const std::string &empty = T("card_hand_empty");
  std::string held = both ? std::string() : ThingActions::Held(creature, hand);
  if (held.empty())
    held = both ? T("card_choose") : empty;
  SearchPick pick;
  if (!Select(key, held,
              [both, hand, &empty](SearchRows &rows) {
                if (!both)
                  AddSearchRow(rows, -2, empty);
                const std::vector<std::string> &choices = ThingActions::HoldChoices();
                // plain things only go into one of the hands
                for (int i = 0; i < (int)choices.size(); ++i)
                  if (ThingActions::ChoiceIsWeapon(i) || hand < 2)
                    AddSearchRow(rows, i, choices[i], ThingActions::ChoiceName(i));
              },
              -1, pick))
    return;
  if (pick.id == -2)
    ThingActions::Empty(creature, hand);
  else
    ThingActions::Hold(creature, hand, pick.id);
}

void CreatureThings(CThing *creature) {
  if (!creature->HasTC(TCI_CARRYING)) {
    CardRows::Note(GetLang().ReadString("CrtData", "cd_hands_unavailable", "Hand slot data unavailable."));
    return;
  }
  Hand(creature, "card_right", 0);
  Hand(creature, "card_left", 1);
  Hand(creature, "card_back1", 2);
  Hand(creature, "card_back2", 3);
  Hand(creature, "card_both", ThingActions::bothHands);

  CPlayer *plr = Game::MainPlayer();
  if (!NpcWeapons::Available() || !plr || creature == plr->GetCharacterThing())
    return;
  int usable[ThingActions::hands];
  bool any = false;
  for (int hand = 0; hand < ThingActions::hands; ++hand) {
    const int choice = ThingActions::HeldChoice(creature, hand);
    usable[hand] = choice >= 0 && ThingActions::CanFightWith(creature, choice) ? choice : -1;
    any = any || usable[hand] >= 0;
  }
  ImGui::BeginDisabled(!any);
  if (Button("card_fight")) {
    // the right hand has the last word
    for (int hand = ThingActions::hands - 1; hand >= 0; --hand)
      if (usable[hand] >= 0)
        ThingActions::FightWith(creature, usable[hand]);
  }
  ImGui::EndDisabled();
  const WeaponChoice::Choice choice = NpcWeapons::Get(creature);
  ImGui::BeginDisabled(!choice.melee && !choice.ranged);
  if (Button("card_fight_own"))
    NpcWeapons::Reset(creature);
  ImGui::EndDisabled();
  CardRows::NewLine();
  if (choice.melee)
    CardRows::Note(GetLang().ReadString("CrtData", "cd_fight_melee_set", "Melee weapon replaced"));
  if (choice.ranged)
    CardRows::Note(GetLang().ReadString("CrtData", "cd_fight_ranged_set", "Ranged weapon replaced"));
}

bool ColourRow(const char *key, float *colour) {
  const std::string &name = T(key);
  CardRows::Row(name, ImGui::GetFrameHeight() * 1.6f);
  ImGui::PushID(key);
  const bool changed = ImGui::ColorEdit3("##v", colour, ImGuiColorEditFlags_NoInputs);
  ImGui::PopID();
  CardRows::EndRow(name, H(key));
  return changed;
}

void Light(State &state) {
  CThing *thing = state.thing;
  CTCLight *light = (CTCLight *)thing->GetTC(TCI_LIGHT);
  if (!light)
    return;
  CardRows::Heading(GetLang().ReadString("Appearance", "ap_light", "Light"));
  bool active = light->m_bActive;
  if (SwitchLine("card_light", &active))
    QueueOnTC<CTCLight>(thing, TCI_LIGHT, [active](CTCLight *light) {
      light->m_bActive = active;
      light->SetOverridden(1);
      light->SetActive(active);
    });
  if (CardRows::Slider(T("card_light_inner"), H("card_light_inner"), &state.inner, 0.0f, 20.0f, "%.1f", true))
    QueueOnTC<CTCLight>(thing, TCI_LIGHT,
                        [radius = state.inner](CTCLight *light) { light->SetInnerRadius(radius); });
  if (CardRows::Slider(T("card_light_outer"), H("card_light_outer"), &state.outer, 0.0f, 50.0f, "%.1f", true))
    QueueOnTC<CTCLight>(thing, TCI_LIGHT,
                        [radius = state.outer](CTCLight *light) { light->SetOuterRadius(radius); });
  if (ColourRow("card_light_color", state.light)) {
    CRGBAFloat colour = {state.light[0], state.light[1], state.light[2], 1.0f};
    QueueOnTC<CTCLight>(thing, TCI_LIGHT, [colour](CTCLight *light) mutable {
      light->SetColour(&colour.GetUINTColor());
    });
  }
}

void Look(State &state, bool creature) {
  CThing *thing = state.thing;
  ThingActions::Look &look = state.look;
  if (CardRows::Slider(T("card_size"), H("card_size"), &look.scale, 0.3f, 2.5f, "%.1f", true))
    ThingActions::ApplyLook(thing, look, ThingActions::lookScale);
  if (creature) {
    const std::string &eyes = T("card_eyes");
    CardRows::Row(eyes, ImGui::GetFontSize() * 12.0f);
    DrawEyeModels(thing, false, "##eyes");
    CardRows::EndRow(eyes, H("card_eyes"));
  }
  float alpha = (float)look.alpha;
  if (CardRows::Slider(T("card_alpha"), H("card_alpha"), &alpha, 0.0f, 255.0f, "%.0f")) {
    look.alpha = (int)alpha;
    ThingActions::ApplyLook(thing, look, ThingActions::lookAlpha);
  }
  if (ColourRow("card_colour", look.colour))
    ThingActions::ApplyLook(thing, look, ThingActions::lookColour);
  if (SwitchLine("card_glow", &look.highlight)) {
    if (look.highlight)
      ThingActions::ApplyLook(thing, look, ThingActions::lookHighlight);
    else
      QueueOnTC<CTCGraphicAppearance>(thing, TCI_GRAPHIC_APPEARANCE_NEW,
                                      [](CTCGraphicAppearance *ga) { ga->ClearHighlighted(ga); });
  }
  if (ColourRow("card_glow_colour", look.highlightColour) && look.highlight)
    ThingActions::ApplyLook(thing, look, ThingActions::lookHighlight);

  DrawCardModel(thing, state.model, !creature);

  if (creature) {
    if (FableBody::CompatibleModels(false, CharacterAppearance::BodyModel(thing)).begin) {
      const std::string &body = T("card_body");
      CardRows::Row(body, ImGui::GetFontSize() * 8.0f);
      DrawCharacterModels(thing, false, "##body");
      CardRows::EndRow(body, H("card_body"));
    }
    if (thing != Game::Hero() && thing->HasTC(TCI_CARRYING)) {
      CardRows::Heading(T("card_weapons"));
      DrawWeaponModels(thing, false);
    }
  }
  Light(state);
}

void Position(State &state) {
  CThing *thing = state.thing;
  CTCPhysicsStandard *physics = (CTCPhysicsStandard *)thing->GetTC(TCI_PHYSICS);
  if (!physics) {
    CardRows::Note(T("card_no_place"));
    return;
  }
  // through the game's reset calls, a plain write leaves the thing sliding from its old place
  ThingTransform::State place;
  const bool writable = ThingTransform::CanWrite(thing) && ThingTransform::Read(thing, place);
  if (!writable) {
    place.position = *physics->GetPosition();
    place.orientation = *physics->GetRHSet();
  }
  bool moved = false;
  const float boxes = ImGui::GetFontSize() * 13.0f;
  const std::string &where = T("card_where");
  CardRows::Row(where, boxes);
  ImGui::BeginDisabled(!writable);
  moved |= ImGui::InputFloat3("##position", &place.position.X, "%.1f");
  if (writable && PasteIntoField(thing))
    moved = false;
  ImGui::EndDisabled();
  CardRows::EndRow(where, H("card_where"));
  if (CardRows::Button(T("card_copy"), ButtonLook::Small, H("card_copy")))
    CopyThing(thing);
  if (CardRows::Button(T("card_paste"), ButtonLook::Small, H("card_paste")))
    PasteThing(thing);
  CardRows::NewLine();
  bool enabled = physics->IsPhysicsEnabled();
  if (SwitchLine("card_physics", &enabled))
    QueueOnTC<CTCPhysicsStandard>(thing, TCI_PHYSICS, [enabled](CTCPhysicsStandard *physics) {
      physics->EnablePhysics(enabled);
    });

  if (CardRows::MoreButton(T("card_more_place"), state.moreOfPlace, ButtonLook::Small, std::string()))
    state.moreOfPlace = !state.moreOfPlace;
  if (state.moreOfPlace) {
    ImGui::BeginDisabled(!writable || !ThingTransform::CanRotate(thing));
    const std::string &forward = T("card_forward");
    CardRows::Row(forward, boxes);
    moved |= ImGui::InputFloat3("##forward", &place.orientation.Forward.X, "%.2f");
    CardRows::EndRow(forward, H("card_forward"));
    const std::string &up = T("card_up");
    CardRows::Row(up, boxes);
    moved |= ImGui::InputFloat3("##up", &place.orientation.Up.X, "%.2f");
    CardRows::EndRow(up, H("card_forward"));
    ImGui::EndDisabled();
    if (thing->HasTC(TCI_HERO_STATS)) {
      CVector velocity = *physics->GetVelocity();
      const std::string &speed = T("card_velocity");
      CardRows::Row(speed, boxes);
      if (ImGui::InputFloat3("##velocity", &velocity.X, "%.1f") && ThingTransform::Valid(velocity))
        *physics->GetVelocity() = velocity;
      CardRows::EndRow(speed, H("card_velocity"));
    }
  }
  if (moved && writable) {
    WorldActions::QueueOnThing(thing, [place](CWorld *, CThing *thing) {
      if (!(reinterpret_cast<unsigned char *>(thing)[0x91] & 1))
        ThingTransform::Write(thing, place);
    });
  }
}

void Marriage(CThing *creature) {
  CardRows::Heading(T("card_marriage"));
  CTCWife *wife = (CTCWife *)creature->GetTC(TCI_WIFE);
  if (Button("card_marryable")) {
    if (ThingActions::OddSpouse(creature))
      CardRows::Ask("marryable");
    else
      ThingActions::MakeMarryable(creature);
  }
  ImGui::BeginDisabled(!wife);
  if (Button("card_marry"))
    ThingActions::Marry(creature);
  if (Button("card_divorce"))
    QueueOnTC<CTCWife>(creature, TCI_WIFE, [](CTCWife *wife) { wife->Divorce(); });
  ImGui::BeginDisabled(creature->IsChild() && wife);
  if (Button("card_sex"))
    QueueOnTC<CTCWife>(creature, TCI_WIFE, [](CTCWife *wife) { wife->HaveSex(); });
  ImGui::EndDisabled();
  ImGui::EndDisabled();
  CardRows::NewLine();
  CardRows::Confirm("marryable",
                    GetLang().ReadString("Confirm", "confirm_marryable",
                                         "The game was not made for a marriage with this creature. It can crash or "
                                         "break your savegame. Save to another slot first. Continue?"),
                    T("card_do"), [creature] { ThingActions::MakeMarryable(creature); });
  ThingActions::DrawDowry(creature);
}

void Animation(State &state) {
  CThing *creature = state.thing;
  AnimationOptions &options = state.animation;
  CardRows::Heading(T("card_animation"));
  ImGui::BeginDisabled(!creature->HasTC(TCI_ANIMATION));
  SearchPick pick;
  if (Select("card_anim", ListName(creature_animations_dir, options.name),
             [](SearchRows &rows) { AddSearchRows(rows, creature_animations_dir); }, -1, pick, true))
    options.name = pick.value;
  SwitchLine("card_loop", &options.looping);
  if (Button("card_play") && creature->HasTC(TCI_SCRIPTED_CONTROL))
    PlayAnimation(creature, options);
  if (CardRows::MoreButton(T("card_anim_more"), state.more, ButtonLook::Small, std::string()))
    state.more = !state.more;
  CardRows::NewLine();
  if (state.more) {
    SwitchLine("card_anim_physics", &options.usePhysics);
    SwitchLine("card_anim_movement", &options.useMovement);
    SwitchLine("card_anim_looking", &options.allowLooking);
    SwitchLine("card_anim_stay", &options.stayOnLastFrame);
    SwitchLine("card_anim_wait", &options.wait);
    const std::string &priority = T("card_anim_priority");
    CardRows::Row(priority, ImGui::GetFontSize() * 7.0f);
    LimitedInt("##priority", &options.priority, 0, 100);
    CardRows::EndRow(priority, H("card_anim_priority"));
    if (options.looping) {
      const std::string &loops = T("card_anim_loops");
      CardRows::Row(loops, ImGui::GetFontSize() * 7.0f);
      LimitedInt("##loops", &options.loops, 0, 1000);
      CardRows::EndRow(loops, H("card_anim_loops"));
    }
  }
  ImGui::EndDisabled();
}

void Modes(CThing *creature) {
  static int mode = 0;
  CardRows::Heading(T("card_modes"));
  ImGui::BeginDisabled(!creature->HasTC(TCI_ENTITY_MODE_MANAGER));
  static ListNames modeList;
  const std::vector<std::string> &names =
      modeList.Get(IM_ARRAYSIZE(szCreatureModeNames), [](int i) -> std::string {
        const std::string *name = TranslationOf(creature_modes_dir, std::to_string(i));
        return name ? *name : szCreatureModeNames[i];
      });
  SearchPick pick;
  if (Select("card_mode", names[mode],
             [&names](SearchRows &rows) {
               for (int i = 0; i < IM_ARRAYSIZE(szCreatureModeNames); ++i)
                 AddSearchRow(rows, i, names[i], szCreatureModeNames[i]);
             },
             mode, pick))
    mode = pick.id;
  const NCreatureMode::EMode chosen = (NCreatureMode::EMode)mode;
  if (Button("card_mode_add"))
    QueueOnTC<CTCCreatureModeManager>(creature, TCI_ENTITY_MODE_MANAGER,
                                      [chosen](CTCCreatureModeManager *modes) { modes->AddMode(chosen); });
  if (Button("card_mode_remove"))
    QueueOnTC<CTCCreatureModeManager>(creature, TCI_ENTITY_MODE_MANAGER,
                                      [chosen](CTCCreatureModeManager *modes) { modes->RemoveMode(chosen); });
  if (Button("card_mode_reset"))
    ThingActions::ResetModes(creature);
  CardRows::NewLine();
  ImGui::EndDisabled();
}

void House(CThing *object) {
  CTCBuyableHouse *house = (CTCBuyableHouse *)object->GetTC(TCI_BUYABLE_HOUSE);
  if (!house)
    return;
  CardRows::Value(T("card_occupied"),
                  house->isBuildingBeingUsed(0) ? T("card_yes") : T("card_no"), H("card_occupied"));
  CardRows::Value(T("card_owner"), house->IsOwnedByPlayer() ? T("card_owner_hero") : T("card_owner_village"),
                  H("card_owner"));
  if (Button("card_give", ButtonLook::Primary))
    CardRows::Ask("own");
  if (Button("card_rent"))
    CardRows::Ask("rent");
  if (Button("card_no_owner", ButtonLook::Danger))
    CardRows::Ask("evict");
  CardRows::NewLine();
  CardRows::Confirm("own", T("card_house_sure"), T("card_do"), [object] {
    QueueOnTC<CTCBuyableHouse>(object, TCI_BUYABLE_HOUSE,
                               [](CTCBuyableHouse *house) { house->SetOwnedByPlayer(true); });
  });
  CardRows::Confirm("rent", T("card_house_sure"), T("card_do"), [object] {
    QueueOnTC<CTCBuyableHouse>(object, TCI_BUYABLE_HOUSE,
                               [](CTCBuyableHouse *house) { house->SetRented(true); });
  });
  CardRows::Confirm("evict", T("card_house_sure"), T("card_evict_yes"), [object] {
    QueueOnTC<CTCBuyableHouse>(object, TCI_BUYABLE_HOUSE, [](CTCBuyableHouse *house) { house->Evict(); });
  });
}

void Doors(CThing *building) {
  const DoorLocks::State doors = DoorLocks::Read(building);
  if (doors.reason == DoorLockRule::noDoors)
    return;
  if (doors.reason != DoorLockRule::can) {
    const char *why = doors.reason == DoorLockRule::script ? "card_door_script" : "card_door_game";
    CardRows::Value(T("card_door"), doors.locked ? T("card_door_shut") : T("card_door_open"), H(why));
    return;
  }
  bool locked = doors.locked;
  if (SwitchLine("card_locked", &locked))
    WorldActions::QueueOnThing(building,
                               [locked](CWorld *, CThing *building) { DoorLocks::Set(building, locked); });
  if (doors.held && Button("card_door_back")) {
    WorldActions::QueueOnThing(building, [](CWorld *, CThing *building) { DoorLocks::Release(building); });
  }
  CardRows::NewLine();
}

void BuildingMain(State &state) {
  CThing *building = state.thing;
  House(building);
  Doors(building);
  if (Button("card_go_building"))
    TeleportHeroTo(building);
  const bool house = building->HasTC(TCI_BUYABLE_HOUSE);
  ImGui::BeginDisabled(!ThingTransform::CanWrite(building));
  if (Button("card_come_building")) {
    if (house)
      CardRows::Ask("move");
    else
      TeleportToHero(building);
  }
  ImGui::EndDisabled();
  HideButton(building);
  CardRows::NewLine();
  CardRows::Confirm("move", T("card_house_sure"), T("card_do"), [building] { TeleportToHero(building); });
  HideQuestion(building);
  Marks(building);
  // a building has no contents tab of its own
  if (building->HasTC(TCI_CONTAINER)) {
    CardRows::Heading(T("card_content"));
    DrawContainerCard(building, state.picking);
  }
  DrawReadableCard(building);
}

void ObjectMain(State &state) {
  CThing *object = state.thing;
  // the game takes the animation for granted, a door without it only gets stuck
  if (object->HasTC(TCI_DOOR) && object->HasTC(TCI_ANIMATION)) {
    if (Button("card_door_do_open"))
      QueueOnTC<CTCDoor>(object, TCI_DOOR, [](CTCDoor *door) { door->Open(true); });
    if (Button("card_door_do_close"))
      QueueOnTC<CTCDoor>(object, TCI_DOOR, [](CTCDoor *door) { door->Close(); });
    CardRows::NewLine();
  }
  ImGui::BeginDisabled(!ThingTransform::CanWrite(object));
  if (Button("card_come", ButtonLook::Primary))
    TeleportToHero(object);
  ImGui::EndDisabled();
  if (Button("card_go"))
    TeleportHeroTo(object);
  CardRows::NewLine();
  HideButton(object);
  if (ThingActions::CanTake(object) && Button("card_take"))
    ThingActions::AddToInventory(object);
  ImGui::BeginDisabled(!CanDelete(object));
  if (Button("card_delete", ButtonLook::Danger))
    CardRows::Ask("delete");
  ImGui::EndDisabled();
  CardRows::NewLine();
  HideQuestion(object);
  CardRows::Confirm("delete", T("card_delete_sure"), T("card_delete"), [object] {
    static DefNameCache names;
    DeleteThing(object, names.Get(object, object_dir).display);
  });
  Marks(object);
  DrawReadableCard(object);
}

// the gizmo of the editor camera, the same rows as on the page of creating
void GizmoRows() {
  if (!DeveloperMode())
    return;
  CardRows::NewLine();
  for (const char *id : {"gmode", "gspace", "gsnap", "gstep", "gang"})
    if (const MenuFunction *fn = FindFunction(id))
      DrawRow(*fn);
  DrawButtons({"gundo"});
}

} // namespace

void CardViews::Draw(State &state, Tab tab, bool creature, bool building) {
  // the last block of the card is closed however the drawing ends
  struct Blocks {
    ~Blocks() { CardRows::EndBlocks(); }
  } blocks;
  switch (tab) {
  case Tab::Main:
    if (creature)
      CreatureMain(state);
    else if (building)
      BuildingMain(state);
    else
      ObjectMain(state);
    break;
  case Tab::Behavior:
    CreatureBehavior(state);
    break;
  case Tab::Opinion:
    CreatureOpinion(state);
    break;
  case Tab::Things:
    CreatureThings(state.thing);
    break;
  case Tab::Content:
    DrawContainerCard(state.thing, state.picking);
    break;
  case Tab::Position:
    Position(state);
    GizmoRows();
    break;
  case Tab::Look:
    Look(state, creature);
    break;
  case Tab::More:
    Marriage(state.thing);
    Animation(state);
    CardRows::Heading(T("card_place"));
    Position(state);
    if (DeveloperMode())
      Modes(state.thing);
    break;
  }
}
