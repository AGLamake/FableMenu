#include "MenuCommon.h"
#include "QuestParts.h"
#include "SearchList.h"
#include <unordered_set>

// Every quest once: the code's list repeats a few script names, and their rows
// in quests.csv keep the indexes
const std::vector<ListedQuest> &ListedQuests() {
  static std::vector<ListedQuest> quests;
  static int generation = -1;
  if (generation != dictionaryGeneration) {
    generation = dictionaryGeneration;
    quests.clear();
    std::unordered_set<std::string> seen;
    for (int i = 0; i < IM_ARRAYSIZE(szBuiltInQuests); ++i) {
      if (!seen.insert(szBuiltInQuests[i]).second)
        continue;
      const std::string *translated = TranslationOf(quests_dir, std::to_string(i));
      quests.push_back({i, translated ? *translated : szBuiltInQuests[i]});
    }
  }
  return quests;
}

QuestFilter &ShownQuests() {
  static QuestFilter filter;
  return filter;
}

// asks the game about every quest of the list, too slow for every frame
void ReadActiveQuests(CQuestManager *q, const QuestFilter &filter,
                             std::vector<ActiveQuest> &quests) {
  quests.clear();
  for (const ListedQuest &quest : ListedQuests()) {
    CCharString scriptName((char *)szBuiltInQuests[quest.index]);
    if (!q->IsQuestActive(&scriptName))
      continue;
    CThing *cardThing = q->GetActiveQuestCardFromScriptName(&scriptName);
    if (!cardThing && !filter.scripts)
      continue;

    std::string name;
    if (cardThing) {
      CTCQuestCard *card = (CTCQuestCard *)cardThing->GetTC(TCI_QUEST_CARD);
      if (!card)
        continue;
      if (filter.core || filter.optional) {
        bool isCore = (filter.core && card->IsRouteToAppearOnMinimap());
        bool isOptional = (filter.optional && card->IsOptional());
        if (!isCore && !isOptional)
          continue;
      }
      if (filter.localized) {
        CWideString localizedName;
        card->GetQuestName(&localizedName);
        wchar_t *text = localizedName.GetWideStringData();
        if (!text)
          continue;
        name = GetUTF8String(text);
        if (name == "NONAME_QUEST")
          continue;
      }
    }
    if (!cardThing || !filter.localized)
      name = quest.name;
    quests.push_back({quest.index, cardThing != nullptr, name});
  }
}

void StopQuest(const char *name) {
  // the list may be a little behind the game
  WorldActions::Queue([name](CWorld *) {
    CCharString str((char *)name);
    CQuestManager *q = CQuestManager::Get();
    if (q && q->IsQuestActive(&str))
      q->DeactivateQuest(&str, 0);
  });
}

void CompleteQuest(const char *name) {
  WorldActions::Queue([name](CWorld *) {
    CCharString str((char *)name);
    CQuestManager *q = CQuestManager::Get();
    if (q && q->IsQuestActive(&str))
      q->SetQuestAsCompleted(&str, 0, 0, 0);
  });
}

void FableMenu::DrawQuestTab() {
  if (!CQuestManager::Get())
    return;

  CQuestManager *q = CQuestManager::Get();
  const std::string questWarning =
      GetLang().ReadString("Confirm", "confirm_quest",
                           "Changing quests can break your savegame. Continue?");

  ImGui::TextWrapped(
      "%s", GetLang()
          .ReadString(
              "Quest", "quest_note",
              "NOTE: Quest changes might break your savegame! To be safe, do "
              "any quest changes on a backup/alternative save.")
          .c_str());

  static std::string scriptName;
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Quest", "quest_status_control", "Status Control")
              .c_str())) {
    ImGui::Text(
        "%s", GetLang().ReadString("Quest", "quest_name", "Quest Name").c_str());
    ImGui::SameLine();
    ShowHelpMarker(GetLang().ReadString("Quest", "quest_manual_help",
        "Typing searches the list; a quest that is not there needs its internal script name. Activating or deactivating quests can break progress; use a backup save.").c_str());
    ImGui::PushItemWidth(-FLT_MIN);
    SearchPick pick;
    if (SearchCombo("##qststatus", ListName(quests_dir, scriptName), [](SearchRows &rows) {
          for (const ListedQuest &quest : ListedQuests())
            AddSearchRow(rows, quest.index, quest.name, szBuiltInQuests[quest.index]);
        }, -1, pick, true))
      scriptName = pick.value;
    ImGui::PopItemWidth();

    if (!scriptName.empty()) {
      if (ConfirmButton(GetLang()
                            .ReadString("Quest", "quest_activate", "Activate")
                            .c_str(),
                        questWarning.c_str(), {-FLT_MIN, 0})) {
        ActivateQuest(scriptName);
      }
      if (ConfirmButton(
              GetLang()
                  .ReadString("Quest", "quest_deactivate", "Deactivate")
                  .c_str(),
              questWarning.c_str(), {-FLT_MIN, 0})) {
        DeactivateQuest(scriptName);
      }
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Tweaks", "quest_active", "Active Quests")
              .c_str())) {
    QuestFilter &filter = ShownQuests();
    static std::vector<ActiveQuest> quests;
    static int readFrame = 0;
    static int readGeneration = -1;

    bool changed = false;
    changed |= ImGui::Checkbox(
        GetLang().ReadString("Tweaks", "quest_core", "Core Quests").c_str(),
        &filter.core);
    ImGui::SameLine();
    changed |= ImGui::Checkbox(
        GetLang()
            .ReadString("Tweaks", "quest_optional", "Optional Quests")
            .c_str(),
        &filter.optional);
    ImGui::SameLine();
    changed |= ImGui::Checkbox(
        GetLang().ReadString("Tweaks", "quest_scripts", "Scripts").c_str(),
        &filter.scripts);
    ImGui::SameLine();
    changed |= ImGui::Checkbox(
        GetLang()
            .ReadString("Tweaks", "quest_localize", "Localize Names")
            .c_str(),
        &filter.localized);

    // twice a second or so
    const int frame = ImGui::GetFrameCount();
    if (changed || readGeneration != dictionaryGeneration || frame - readFrame >= 30) {
      readFrame = frame;
      readGeneration = dictionaryGeneration;
      ReadActiveQuests(q, filter, quests);
    }

    ImGui::BeginChild("#qlist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);
    for (const ActiveQuest &quest : quests) {
      const char *questName = szBuiltInQuests[quest.index];
      ImGui::LabelText("", "%s", quest.name.c_str());
      ImGui::SameLine();
      ImGui::PushID(quest.index);
      if (ConfirmButton(
              GetLang()
                  .ReadString("Tweaks", "quest_btn_deactivate", "Deactivate")
                  .c_str(),
              questWarning.c_str())) {
        StopQuest(questName);
      }
      if (quest.hasCard) {
        ImGui::SameLine();
        if (ConfirmButton(
                GetLang()
                    .ReadString("Tweaks", "quest_btn_complete", "Complete")
                    .c_str(),
                questWarning.c_str())) {
          CompleteQuest(questName);
        }
      }
      ImGui::PopID();
    }
    ImGui::EndChild();
  }

  if (ImGui::CollapsingHeader(
          GetLang().ReadString("Tweaks", "tweaks_text", "Tweaks").c_str())) {
    {
      PatchGuard guard(CodePatches::NoBodyguardsLimit);
      if (ImGui::Checkbox(
              GetLang()
                  .ReadString("Tweaks", "quest_no_bg_limit", "No Bodyguards Limit")
                  .c_str(),
              &m_bNoBodyGuardsLimit))
        RememberToggle(RT_NO_BODYGUARDS_LIMIT, m_bNoBodyGuardsLimit);
    }
    ImGui::SameLine();
    ShowHelpMarker(
        GetLang()
            .ReadString("Tweaks", "quest_bg_help",
                        "Allows to hire all bodyguards. Default limit is 2.")
            .c_str());
  }
}
