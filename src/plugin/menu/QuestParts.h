// The quest tab's parts the new menu uses too
#pragma once
#include <string>
#include <vector>

class CQuestManager;

struct ListedQuest {
  int index; // of szBuiltInQuests
  std::string name;
};

const std::vector<ListedQuest> &ListedQuests();

struct QuestFilter {
  bool core = false;
  bool optional = false;
  bool scripts = false;
  bool localized = false;
};

// what the active list shows, the same in both menus
QuestFilter &ShownQuests();

struct ActiveQuest {
  int index;
  bool hasCard;
  std::string name;
};

// asks the game about every quest of the list, too slow for every frame
void ReadActiveQuests(CQuestManager *q, const QuestFilter &filter, std::vector<ActiveQuest> &quests);

// these run from the next world update, the first two tell how it went
void ActivateQuest(const std::string &name);
void DeactivateQuest(const std::string &name);
// for a quest of the active list, by its script name
void StopQuest(const char *name);
void CompleteQuest(const char *name);
