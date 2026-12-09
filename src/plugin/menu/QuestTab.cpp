#include "MenuCommon.h"

// the list repeats a few script names; their rows in quests.csv keep the indexes
static bool RepeatsEarlierQuest(int index) {
  for (int i = 0; i < index; ++i) {
    if (strcmp(szBuiltInQuests[i], szBuiltInQuests[index]) == 0)
      return true;
  }
  return false;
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

  static char scriptName[256] = {};
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Quest", "quest_status_control", "Status Control")
              .c_str())) {
    ImGui::Text(
        "%s", GetLang().ReadString("Quest", "quest_name", "Quest Name").c_str());
    static bool writeName = false;
    if (!DeveloperMode())
      writeName = false;

    ImGui::PushItemWidth(-FLT_MIN);

    if (!writeName) {
      std::string currentQuest = scriptName;
      auto current = findValue(quests_dir, currentQuest);
      if (!isPairEmpty(current)) {
        currentQuest = current.second.translate;
      }

      if (ImGui::BeginCombo("#qststatus", currentQuest.c_str())) {
        for (int n = 0; n < IM_ARRAYSIZE(szBuiltInQuests); n++) {
          if (RepeatsEarlierQuest(n))
            continue;
          std::string displayText = szBuiltInQuests[n];
          auto result = getById(quests_dir, n);
          if (!isPairEmpty(result)) {
            displayText = result.second.translate;
          }

          bool is_selected = (strcmp(scriptName, szBuiltInQuests[n]) == 0);
          ImGui::PushID(n);
          if (ImGui::Selectable(displayText.c_str(), is_selected))
            sprintf(scriptName, szBuiltInQuests[n]);
          ImGui::PopID();
          if (is_selected)
            ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      }
    } else {
      ImGui::InputText("##quest", scriptName, sizeof(scriptName));
    }
    if (DeveloperMode()) {
      ImGui::Checkbox(
          GetLang()
              .ReadString("Quest", "quest_manual_input", "Manual Input")
              .c_str(),
          &writeName);
      ImGui::SameLine();
      ShowHelpMarker(GetLang().ReadString("Quest", "quest_manual_help",
          "Manual input expects the quest's internal script name, not its displayed title. Activating or deactivating quests can break progress; use a backup save.").c_str());
    }

    ImGui::PopItemWidth();

    if (strlen(scriptName) > 0) {
      if (ConfirmButton(GetLang()
                            .ReadString("Quest", "quest_activate", "Activate")
                            .c_str(),
                        questWarning.c_str(), {-FLT_MIN, 0})) {
        CCharString str(scriptName);
        if (q->IsQuestActive(&str)) {
          Notifications->SetNotificationTime(2500);
          Notifications->PushNotification(
              GetLang()
                  .ReadString("Quest", "quest_already_active",
                              "Quest \"%s\" is already active!")
                  .c_str(),
              scriptName);
        } else {
          if (q->ActivateQuest(&str, false, true)) {
            Notifications->SetNotificationTime(2500);
            Notifications->PushNotification(
                GetLang()
                    .ReadString("Quest", "quest_activated",
                                "Quest \"%s\" activated!")
                    .c_str(),
                scriptName);
          } else {
            Notifications->SetNotificationTime(2500);
            Notifications->PushNotification(
                GetLang()
                    .ReadString("Quest", "quest_failed",
                                "Failed to activate quest \"%s\"!")
                    .c_str(),
                scriptName);
          }
        }
      }
      if (ConfirmButton(
              GetLang()
                  .ReadString("Quest", "quest_deactivate", "Deactivate")
                  .c_str(),
              questWarning.c_str(), {-FLT_MIN, 0})) {
        CCharString str(scriptName);
        if (!q->IsQuestActive(&str)) {
          Notifications->SetNotificationTime(2500);
          Notifications->PushNotification(
              GetLang()
                  .ReadString("Quest", "quest_not_active",
                              "Quest \"%s\" is not active!")
                  .c_str(),
              scriptName);
        } else {
          q->DeactivateQuest(&str, 0);
          Notifications->SetNotificationTime(2500);
          Notifications->PushNotification(
              GetLang()
                  .ReadString("Quest", "quest_deactivated",
                              "Quest \"%s\" deactivated!")
                  .c_str(),
              scriptName);
        }
      }
    }
  }
  if (ImGui::CollapsingHeader(
          GetLang()
              .ReadString("Tweaks", "quest_active", "Active Quests")
              .c_str())) {
    static bool coreQuest = false;
    static bool optionalQuests = false;
    static bool scriptQuests = false;
    static bool localizedQuests = false;

    ImGui::Checkbox(
        GetLang().ReadString("Tweaks", "quest_core", "Core Quests").c_str(),
        &coreQuest);
    ImGui::SameLine();
    ImGui::Checkbox(
        GetLang()
            .ReadString("Tweaks", "quest_optional", "Optional Quests")
            .c_str(),
        &optionalQuests);
    ImGui::SameLine();
    ImGui::Checkbox(
        GetLang().ReadString("Tweaks", "quest_scripts", "Scripts").c_str(),
        &scriptQuests);
    ImGui::SameLine();
    ImGui::Checkbox(
        GetLang()
            .ReadString("Tweaks", "quest_localize", "Localize Names")
            .c_str(),
        &localizedQuests);

    ImGui::BeginChild("#qlist", {0, -ImGui::GetFrameHeightWithSpacing()}, true);
    for (int i = 0; i < IM_ARRAYSIZE(szBuiltInQuests); i++) {
      if (RepeatsEarlierQuest(i))
        continue;
      CCharString quest_name((char *)szBuiltInQuests[i]);
      const char *localizedName = "NONAME_QUEST";

      if (q->IsQuestActive(&quest_name)) {
        CThing *cardThing = q->GetActiveQuestCardFromScriptName(&quest_name);
        bool isScript = !cardThing;

        if (isScript && !scriptQuests) {
          continue;
        }

        if (!isScript) {
          CTCQuestCard *card = (CTCQuestCard *)cardThing->GetTC(TCI_QUEST_CARD);
          if (!card)
            continue;

          if (localizedQuests) {
            CWideString name;
            card->GetQuestName(&name);
            // an empty name would leave the previous quest's text in the buffer
            if (wchar_t *text = name.GetWideStringData())
              localizedName = GetUTF8String(text);
          }

          if (coreQuest || optionalQuests) {
            bool isCore = (coreQuest && card->IsRouteToAppearOnMinimap());
            bool isOptional = (optionalQuests && card->IsOptional());

            if (!isCore && !isOptional) {
              continue;
            }
          }
        }

        if (localizedQuests && !isScript) {
          if (strcmp(localizedName, "NONAME_QUEST") == 0) {
            continue;
          }

          ImGui::LabelText("", "%s", localizedName);
        } else {
          auto result = getById(quests_dir, i);
          ImGui::LabelText("", "%s", isPairEmpty(result)
                                   ? szBuiltInQuests[i]
                                   : result.second.translate.c_str());
        }
        ImGui::SameLine();
        ImGui::PushID(i);
        if (ConfirmButton(
                GetLang()
                    .ReadString("Tweaks", "quest_btn_deactivate", "Deactivate")
                    .c_str(),
                questWarning.c_str())) {
          q->DeactivateQuest(&quest_name, 0);
        }
        if (cardThing) {
          ImGui::SameLine();
          if (ConfirmButton(
                  GetLang()
                      .ReadString("Tweaks", "quest_btn_complete", "Complete")
                      .c_str(),
                  questWarning.c_str())) {
            CTCQuestCard *card =
                (CTCQuestCard *)cardThing->GetTC(TCI_QUEST_CARD);
            q->SetQuestAsCompleted(&quest_name, 0, 0, 0);
          }
        }
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
#ifdef _DEBUG
    if (disabledQuestOwner && disabledQuestOwner != q) {
      disabledQuestNames.clear();
      disabledQuestOwner = nullptr;
    }
    std::vector<std::string> activeQuestNames;
    const bool capturedActiveQuests = q->GetActiveQuestNames(activeQuestNames);
    if ((!capturedActiveQuests || !activeQuestNames.empty()) &&
        ConfirmButton(GetLang()
                          .ReadString("Tweaks", "quest_deactivate_all", "Deactivate All")
                          .c_str(),
                      questWarning.c_str(), {-FLT_MIN, 0})) {
      if (capturedActiveQuests && !activeQuestNames.empty()) {
        for (const auto &name : activeQuestNames) {
          if (std::find(disabledQuestNames.begin(), disabledQuestNames.end(), name) ==
              disabledQuestNames.end())
            disabledQuestNames.push_back(name);
        }
        disabledQuestOwner = q;
        q->DeactivateAllQuests();
        Notifications->SetNotificationTime(2500);
        Notifications->PushNotification(
            GetLang()
                .ReadString("Tweaks", "quest_all_deactivated", "All quests deactivated! (%d)")
                .c_str(),
            static_cast<int>(activeQuestNames.size()));
      } else {
        Notifications->SetNotificationTime(2500);
        Notifications->PushNotification(
            "%s", GetLang()
                      .ReadString("Tweaks", "quest_snapshot_failed",
                                  "Could not capture active quests; nothing was deactivated.")
                      .c_str());
      }
    }
    if (!disabledQuestNames.empty() &&
        ImGui::Button(GetLang()
                          .ReadString("Tweaks", "quest_restore_all", "Restore Deactivated")
                          .c_str(),
                      {-FLT_MIN, 0})) {
      std::vector<std::string> failed;
      int restored = 0;
      for (const auto &name : disabledQuestNames) {
        CCharString questName(const_cast<char *>(name.c_str()));
        if (q->IsQuestActive(&questName))
          continue;
        if (q->ActivateQuest(&questName, false, true))
          ++restored;
        else
          failed.push_back(name);
      }
      disabledQuestNames.swap(failed);
      if (disabledQuestNames.empty())
        disabledQuestOwner = nullptr;
      Notifications->SetNotificationTime(3500);
      Notifications->PushNotification(
          GetLang().ReadString("Tweaks", "quest_restore_result", "Restored: %d; failed: %d").c_str(),
          restored, static_cast<int>(disabledQuestNames.size()));
    }
#endif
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
    if (ImGui::Checkbox(GetLang()
                            .ReadString("Tweaks", "quest_lock_region",
                                        "Locking Leave Quest Region")
                            .c_str(),
                        &NGlobalConsole::GEnableRegionLockingSaveSystem))
      RememberToggle(RT_REGION_LOCKING, NGlobalConsole::GEnableRegionLockingSaveSystem);
  }
}
