#include "Sections.h"
#include "../../Favorites.h"
#include "HeroCommon.h"
#include "../NewMenu.h"
#include "../Strings.h"
#include "../Widgets.h"
#include "../../menu/QuestParts.h"
#include "../../menu/SearchList.h"

// The active quests and the list of all of them

// the old quest tab changes quests through these too
static void ActivateNow(const std::string &name) {
  CQuestManager *q = CQuestManager::Get();
  if (!q)
    return;
  CCharString str((char *)name.c_str());
  std::string message;
  if (q->IsQuestActive(&str))
    message = GetLang().ReadString("Quest", "quest_already_active",
                                   "Quest \"%s\" is already active!");
  else if (q->ActivateQuest(&str, false, true))
    message = GetLang().ReadString("Quest", "quest_activated",
                                   "Quest \"%s\" activated!");
  else
    message = GetLang().ReadString("Quest", "quest_failed",
                                   "Failed to activate quest \"%s\"!");
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(message.c_str(), name.c_str());
}

static void DeactivateNow(const std::string &name) {
  CQuestManager *q = CQuestManager::Get();
  if (!q)
    return;
  CCharString str((char *)name.c_str());
  std::string message;
  if (!q->IsQuestActive(&str)) {
    message = GetLang().ReadString("Quest", "quest_not_active",
                                   "Quest \"%s\" is not active!");
  } else {
    q->DeactivateQuest(&str, 0);
    message = GetLang().ReadString("Quest", "quest_deactivated",
                                   "Quest \"%s\" deactivated!");
  }
  Notifications->SetNotificationTime(2500);
  Notifications->PushNotification(message.c_str(), name.c_str());
}

void ActivateQuest(const std::string &name) {
  WorldActions::Queue([name](CWorld *) { ActivateNow(name); });
}

void DeactivateQuest(const std::string &name) {
  WorldActions::Queue([name](CWorld *) { DeactivateNow(name); });
}

namespace {

const unsigned flags = FnInGame | FnPinnable;

// the quest typed or picked in the row below the list, by its script name
std::string picked;

std::vector<ActiveQuest> active;
// every active quest, the list of all asks which to offer
std::vector<ActiveQuest> running;

// twice a second or so
void Read(std::vector<ActiveQuest> &quests, const QuestFilter &filter, int &readFrame) {
  CQuestManager *q = CQuestManager::Get();
  const int frame = ImGui::GetFrameCount();
  if (!q) {
    quests.clear();
  } else if (frame - readFrame >= 30 || frame < readFrame) {
    readFrame = frame;
    ReadActiveQuests(q, filter, quests);
  }
}

int activeRead = -1000, runningRead = -1000;
// a change asked for shows at the next reading
void Stale() { activeRead = runningRead = -1000; }

void Note(const std::string &text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", text.c_str());
  ImGui::PopTextWrapPos();
}

std::string Question() {
  return GetLang().ReadString("Confirm", "confirm_quest", "Changing quests can break your savegame. Continue?");
}

float ButtonWidth(const std::string &label) {
  return ButtonWidth(label.c_str(), ButtonLook::Plain);
}

// the name, then the cursor where buttons of this width end at the right edge
void RightOf(const std::string &name, float buttons) {
  const float left = ImGui::GetCursorPosX();
  const float width = ImGui::GetContentRegionAvail().x;
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(name.c_str());
  ImGui::SameLine();
  ImGui::SetCursorPosX((std::max)(ImGui::GetCursorPosX(), left + width - buttons));
}

void FilterChip(const char *id, bool &value) {
  if (Chip(NewMenuText("Functions", id).c_str(), value)) {
    value = !value;
    Stale();
  }
  NewMenu::MarkRow(id);
}

void Active(const std::string &) {
  QuestFilter &filter = ShownQuests();
  FilterChip("qcore", filter.core);
  ImGui::SameLine();
  FilterChip("qopt", filter.optional);
  ImGui::SameLine();
  FilterChip("qscr", filter.scripts);
  ImGui::SameLine();
  FilterChip("qloc", filter.localized);

  Read(active, filter, activeRead);
  if (active.empty()) {
    Note(NewMenuText("NewMenu", "quest_none"));
    return;
  }
  const std::string complete = GetLang().ReadString("Tweaks", "quest_btn_complete", "Complete");
  const std::string stop = GetLang().ReadString("Tweaks", "quest_btn_deactivate", "Deactivate");
  for (const ActiveQuest &quest : active) {
    const char *script = szBuiltInQuests[quest.index];
    const std::string finishId = "qc" + std::to_string(quest.index);
    const std::string stopId = "qd" + std::to_string(quest.index);
    ImGui::PushID(quest.index);
    float buttons = ButtonWidth(stop);
    if (quest.hasCard)
      buttons += ButtonWidth(complete) + ImGui::GetStyle().ItemSpacing.x;
    RightOf(quest.name, buttons);
    if (quest.hasCard) {
      if (MenuButton(complete.c_str()))
        AskConfirm(finishId);
      ImGui::SameLine();
    }
    if (MenuButton(stop.c_str()))
      AskConfirm(stopId);
    DrawConfirm(finishId.c_str(), Question().c_str(), [script] {
      CompleteQuest(script);
      Stale();
    });
    DrawConfirm(stopId.c_str(), Question().c_str(), [script] {
      StopQuest(script);
      Stale();
    });
    ImGui::PopID();
  }
}

void All(const std::string &) {
  static char find[64] = "";
  Note(GetLang().ReadString("Quest", "quest_note",
      "NOTE: Quest changes might break your savegame! To be safe, do any quest changes on a backup/alternative save."));
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::InputTextWithHint("##find", NewMenuText("NewMenu", "quest_search").c_str(), find, IM_ARRAYSIZE(find));

  QuestFilter everything;
  everything.scripts = true;
  Read(running, everything, runningRead);
  std::vector<bool> on(NUM_BUILTIN_QUESTS);
  for (const ActiveQuest &quest : running)
    on[quest.index] = true;

  const std::string lowered = ToLowerUTF8(find);
  std::vector<const ListedQuest *> shown;
  for (const ListedQuest &quest : ListedQuests())
    if (ToLowerUTF8(quest.name.c_str()).find(lowered) != std::string::npos ||
        ToLowerUTF8(szBuiltInQuests[quest.index]).find(lowered) != std::string::npos)
      shown.push_back(&quest);
  Favorites::First("quests", shown,
                   [](const ListedQuest *quest) { return std::string(szBuiltInQuests[quest->index]); });

  const std::string activate = GetLang().ReadString("Quest", "quest_activate", "Activate");
  const std::string deactivate = GetLang().ReadString("Quest", "quest_deactivate", "Deactivate");
  if (shown.empty()) {
    Note(NewMenuText("NewMenu", "nothing_found"));
  } else {
    ImGui::BeginChild("##quests", {0.0f, ListHeight((int)shown.size(), ImGui::GetFrameHeightWithSpacing())});
    for (const ListedQuest *quest : shown) {
      const bool isOn = on[quest->index];
      const std::string &label = isOn ? deactivate : activate;
      const std::string id = "qa" + std::to_string(quest->index);
      ImGui::PushID(quest->index);
      FavoriteStar("quests", szBuiltInQuests[quest->index], ImGui::GetFrameHeight());
      ImGui::SameLine();
      RightOf(quest->name, ButtonWidth(label));
      if (MenuButton(label.c_str()))
        AskConfirm(id);
      const char *script = szBuiltInQuests[quest->index];
      DrawConfirm(id.c_str(), Question().c_str(), [script, isOn] {
        if (isOn)
          DeactivateQuest(script);
        else
          ActivateQuest(script);
        Stale();
      });
      ImGui::PopID();
    }
    ImGui::EndChild();
    ListDone();
  }

  // for a quest the list does not have
  Note(GetLang().ReadString("Quest", "quest_manual_help",
      "Typing searches the list; a quest that is not there needs its internal script name. Activating or deactivating quests can break progress; use a backup save."));
  DrawFunction("qname");
  DrawButtons({"qon", "qoff"});
}

bool Named() { return CQuestManager::Get() && !picked.empty(); }

} // namespace

void RegisterQuestSection() {
  RegisterFunctions({
      FnBlock("~quests_on", FnInGame, Active),
      Option("qcore", FnInGame, &ShownQuests().core),
      Option("qopt", FnInGame, &ShownQuests().optional),
      Option("qscr", FnInGame, &ShownQuests().scripts),
      Option("qloc", FnInGame, &ShownQuests().localized),

      FnBlock("~quests_all", FnInGame, All),
      Picker("qname", FnInGame,
             [] {
               SearchPick pick;
               if (SearchCombo("##qname", ListName(quests_dir, picked), [](SearchRows &rows) {
                     for (const ListedQuest &quest : ListedQuests())
                       AddSearchRow(rows, quest.index, quest.name, szBuiltInQuests[quest.index]);
                   }, -1, pick, true, 0, "quests"))
                 picked = pick.value;
             }),
      When(Named, FnButton("qon", flags | FnConfirm,
                           [] {
                             ActivateQuest(picked);
                             Stale();
                           })),
      When(Named, FnButton("qoff", flags | FnConfirm,
                           [] {
                             DeactivateQuest(picked);
                             Stale();
                           })),
  });
}
