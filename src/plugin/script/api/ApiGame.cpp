#include "ApiCommon.h"
#include "../../Menu.h"
#include "../../menu/QuestParts.h"
#include "../../menu/WorldParts.h"
#include "../../GameFlow.h"
#include "../../HeroSnapshot.h"
#include "../../../fable/QuestManager.h"

// The camera of the game, the screen, quests, timers and the game itself.
// Left out on purpose: Error (made to stop the game), Pause (waits inside the
// call, use wait()), the on screen message with a colour and the questions,
// whose answer can't be read.

namespace Api {

namespace {

#define SCRIPT_ACTION(name, method)                                                                                    \
  int name(lua_State *L) {                                                                                             \
    CGameScriptInterface *script = Script(L);                                                                          \
    Guarded(L, #method, [&] { script->method(); });                                                                    \
    return 0;                                                                                                          \
  }
#define SCRIPT_QUESTION(name, method)                                                                                  \
  int name(lua_State *L) {                                                                                             \
    CGameScriptInterface *script = Script(L);                                                                          \
    bool answer = false;                                                                                               \
    Guarded(L, #method, [&] { answer = script->method(); });                                                           \
    lua_pushboolean(L, answer);                                                                                        \
    return 1;                                                                                                          \
  }

SCRIPT_ACTION(CameraBack, CameraDefault)
SCRIPT_ACTION(FadeIn, FadeScreenIn)
SCRIPT_ACTION(RemoveQuestCards, RemoveAllAvailableQuestCardsFromGuild)
SCRIPT_ACTION(RemoveQuestInfo, RemoveAllQuestInfoElements)
SCRIPT_ACTION(ExitToMenu, ResetToFrontEnd)
SCRIPT_QUESTION(CameraScripted, IsCameraInScriptedMode)
SCRIPT_QUESTION(OnQuest, IsHeroOnQuest)
SCRIPT_QUESTION(InfoAllowed, IsSafeToDisplayGameInfo)
SCRIPT_QUESTION(CutscenePlaying, IsInCutscene)
SCRIPT_QUESTION(CombatMusic, IsDangerMusicEnabled)
SCRIPT_QUESTION(CanSaveNow, IsSavingEnabled)
#undef SCRIPT_ACTION
#undef SCRIPT_QUESTION

// switches the game has no getter of, the value set is answered
#define SCRIPT_SWITCH(get, set, method, was)                                                                           \
  bool get##Value = was;                                                                                               \
  int get(lua_State *L) {                                                                                              \
    lua_pushboolean(L, get##Value);                                                                                    \
    return 1;                                                                                                          \
  }                                                                                                                    \
  int set(lua_State *L) {                                                                                              \
    const bool on = Boolean(L, 2, "value");                                                                            \
    CGameScriptInterface *script = Script(L);                                                                          \
    Guarded(L, #method, [&] { script->method(on); });                                                                  \
    get##Value = on;                                                                                                   \
    return 0;                                                                                                          \
  }

SCRIPT_SWITCH(Clock, SetClock, DisplayTime, false)
SCRIPT_SWITCH(MoneyBag, SetMoneyBag, DisplayMoneyBag, false)
SCRIPT_SWITCH(GuildMessages, SetGuildMessages, SetGuildMasterMessages, true)
SCRIPT_SWITCH(Skippable, SetSkippable, SetCutsceneSkippable, false)
#undef SCRIPT_SWITCH

int SetCombatMusic(lua_State *L) {
  const bool on = Boolean(L, 2, "combat_music");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "combat_music", [&] { script->EnableDangerMusic(on); });
  return 0;
}

int CameraCircle(lua_State *L) {
  const CVector center = GameVector(L, 2, "center"), dolly = GameVector(L, 3, "dolly");
  const float seconds = static_cast<float>(Number(L, 4, "seconds"));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_circle", [&] { script->CameraCircleAroundPos(&center, &dolly, seconds); });
  return 0;
}

int CameraMove(lua_State *L) {
  const CVector from = GameVector(L, 2, "from"), to = GameVector(L, 3, "to");
  const float seconds = static_cast<float>(Number(L, 4, "seconds"));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_move", [&] { script->CameraMoveToPosAndLookAtPos(&from, &to, seconds); });
  return 0;
}

int CameraMoveLookingAt(lua_State *L) {
  const CVector from = GameVector(L, 2, "from"), to = GameVector(L, 3, "to"), look = GameVector(L, 4, "look");
  const float seconds = static_cast<float>(Number(L, 5, "seconds"));
  const float fov = static_cast<float>(Number(L, 6, "fov"));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_move_looking_at",
          [&] { script->CameraMoveBetweenLookingAt(&from, &to, &look, seconds, fov); });
  return 0;
}

int CameraShake(lua_State *L) {
  const float intensity = static_cast<float>(Number(L, 2, "intensity"));
  const float seconds = static_cast<float>(Number(L, 3, "seconds"));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_shake", [&] { script->CameraShake(intensity, seconds); });
  return 0;
}

int CameraEarthquake(lua_State *L) {
  const CVector position = GameVector(L, 2, "pos");
  const float intensity = static_cast<float>(Number(L, 3, "intensity"));
  const float seconds = static_cast<float>(Number(L, 4, "seconds"));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_earthquake", [&] { script->CameraEarthquakeIntensityAtPos(&position, intensity, seconds); });
  return 0;
}

int CameraSees(lua_State *L) {
  const CVector position = GameVector(L, 2, "pos");
  CGameScriptInterface *script = Script(L);
  bool visible = false;
  Guarded(L, "camera_sees", [&] { visible = script->IsCameraPosOnScreen(&position); });
  lua_pushboolean(L, visible);
  return 1;
}

int MiniGameInfo(lua_State *L) {
  const bool on = Boolean(L, 2, "on");
  const int kind = Integer(L, 3, "kind");
  if (kind < MINIGAME_NONE || kind > MINIGAME_ORACLE)
    Fail(L, "out_of_range", "api_out_of_range", "'%1' is out of range", "kind");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "minigame_info", [&] { script->DisplayMiniGameInfo(on, static_cast<EMiniGameType>(kind)); });
  return 0;
}

float Seconds(lua_State *L, int index) {
  return lua_isnoneornil(L, index) ? 3.0f : static_cast<float>(Number(L, index, "seconds"));
}

int Message(lua_State *L) {
  const std::string text = GameText(L, 2, "text");
  const float seconds = Seconds(L, 3);
  CGameScriptInterface *script = Script(L);
  CCharString message(const_cast<char *>(text.c_str()));
  Guarded(L, "message", [&] { script->ShowOnScreenMessage(&message, seconds); });
  return 0;
}

int Title(lua_State *L) {
  const std::string text = GameText(L, 2, "text");
  const float seconds = Seconds(L, 3);
  CGameScriptInterface *script = Script(L);
  CCharString message(const_cast<char *>(text.c_str()));
  Guarded(L, "title", [&] { script->AddScreenTitleMessage(&message, seconds, nullptr); });
  return 0;
}

int InfoMessage(lua_State *L) {
  const std::string text = GameText(L, 2, "tag");
  CGameScriptInterface *script = Script(L);
  CCharString tag(const_cast<char *>(text.c_str()));
  Guarded(L, "info_message", [&] { script->DisplayGameInfo(&tag); });
  return 0;
}

int FadeOut(lua_State *L) {
  const float fadeIn = static_cast<float>(Number(L, 2, "fade_in"));
  const float fadeOut = static_cast<float>(Number(L, 3, "fade_out"));
  CGameScriptInterface *script = Script(L);
  bool done = false;
  Guarded(L, "fade_out", [&] { done = script->FadeScreenOut(fadeIn, fadeOut, CRGBAColour(0, 0, 0, 255)); });
  lua_pushboolean(L, done);
  return 1;
}

int MinimapGraphic(lua_State *L) {
  const std::string text = GameText(L, 2, "name");
  CGameScriptInterface *script = Script(L);
  CCharString name(const_cast<char *>(text.c_str()));
  int graphic = 0;
  Guarded(L, "minimap_graphic", [&] { graphic = script->GetMiniMapGraphic(&name); });
  lua_pushinteger(L, graphic);
  return 1;
}

const char *QuestName(int i) { return szBuiltInQuests[ListedQuests()[i].index]; }

CQuestManager *Quests(lua_State *L) {
  CQuestManager *quests = CQuestManager::Get();
  if (!quests)
    NoWorld(L);
  return quests;
}

int QuestActive(lua_State *L) {
  CQuestManager *quests = Quests(L);
  CCharString name(const_cast<char *>(QuestName(Test(L, 1)->item)));
  lua_pushboolean(L, quests->IsQuestActive(&name));
  return 1;
}

int QuestCompleted(lua_State *L) {
  CQuestManager *quests = Quests(L);
  CCharString name(const_cast<char *>(QuestName(Test(L, 1)->item)));
  lua_pushboolean(L, quests->IsQuestCompleted(&name));
  return 1;
}

int Activate(lua_State *L) {
  Quests(L);
  ActivateQuest(QuestName(Test(L, 1)->item));
  return Applied(L);
}

int Deactivate(lua_State *L) {
  Quests(L);
  DeactivateQuest(QuestName(Test(L, 1)->item));
  return Applied(L);
}

// active with a card of its own
bool HasCard(lua_State *L) {
  CQuestManager *quests = Quests(L);
  CCharString name(const_cast<char *>(QuestName(Test(L, 1)->item)));
  return quests->IsQuestActive(&name) && quests->GetActiveQuestCardFromScriptName(&name);
}

int QuestHasCard(lua_State *L) {
  lua_pushboolean(L, HasCard(L));
  return 1;
}

int Complete(lua_State *L) {
  if (!HasCard(L))
    Fail(L, "unavailable", "api_no_quest_card", "the quest is not active or has no card");
  CompleteQuest(QuestName(Test(L, 1)->item));
  return Applied(L);
}

// the list of the menu, with its filters
int ActiveQuests(lua_State *L) {
  QuestFilter filter;
  filter.core = Flag(L, 2, "core", false);
  filter.optional = Flag(L, 2, "optional", false);
  filter.scripts = Flag(L, 2, "scripts", false);
  filter.localized = Flag(L, 2, "localized", false);
  std::vector<ActiveQuest> active;
  ReadActiveQuests(Quests(L), filter, active);

  lua_createtable(L, static_cast<int>(active.size()), 0);
  int count = 0;
  const std::vector<ListedQuest> &listed = ListedQuests();
  for (const ActiveQuest &quest : active) {
    for (size_t i = 0; i < listed.size(); i++) {
      if (listed[i].index != quest.index)
        continue;
      PushItem(L, "Quests", static_cast<int>(i));
      lua_rawseti(L, -2, ++count);
      break;
    }
  }
  return 1;
}

std::string TypedQuest(lua_State *L) {
  const std::string name = GameText(L, 2, "name");
  if (name.empty())
    Fail(L, "bad_value", "api_need_text", "a text is needed here");
  Quests(L);
  return name;
}

int ActivateByName(lua_State *L) {
  ActivateQuest(TypedQuest(L));
  return Applied(L);
}

int DeactivateByName(lua_State *L) {
  DeactivateQuest(TypedQuest(L));
  return Applied(L);
}

int &TimerId(lua_State *L) {
  const Object &self = *Test(L, 1);
  return *static_cast<int *>(self.data);
}

int CreateTimer(lua_State *L) {
  const int seconds = lua_isnoneornil(L, 2) ? 0 : Integer(L, 2, "seconds");
  CGameScriptInterface *script = Script(L);
  int *timer = new int(0);
  Push(L, "Timer", timer, [](void *data) { delete static_cast<int *>(data); });
  Guarded(L, "timer", [&] {
    *timer = script->RegisterTimer();
    if (seconds)
      script->SetTimer(*timer, seconds);
  });
  return 1;
}

int TimerSeconds(lua_State *L) {
  const int timer = TimerId(L);
  CGameScriptInterface *script = Script(L);
  int seconds = 0;
  Guarded(L, "timer", [&] { seconds = script->GetTimer(timer); });
  lua_pushinteger(L, seconds);
  return 1;
}

int SetTimerSeconds(lua_State *L) {
  const int timer = TimerId(L);
  const int seconds = Integer(L, 2, "seconds");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "timer", [&] { script->SetTimer(timer, seconds); });
  return 0;
}

int RemoveTimer(lua_State *L) {
  const int timer = TimerId(L);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "timer", [&] { script->DeregisterTimer(timer); });
  return 0;
}

int SetSavePoint(lua_State *L) {
  const CVector position = GameVector(L, 2, "pos");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_save_point", [&] { script->SetSaveGameMarkerPos(&position); });
  return 0;
}

int Version(lua_State *L) {
  lua_pushstring(L, FABLEMENU_VERSION);
  return 1;
}

// grows with every change of the API that can break a script
int ApiVersion(lua_State *L) {
  lua_pushinteger(L, 1);
  return 1;
}

void RegisterSources() {
  Items quests;
  quests.count = [](int) { return static_cast<int>(ListedQuests().size()); };
  quests.id = [](int, int i) { return std::string(QuestName(i)); };
  quests.name = [](int, int i) { return ListedQuests()[i].name; };
  Source("quests", quests);
}

} // namespace

int SaveBlocked(lua_State *L) {
  const GameFlow::SaveBlock block = GameFlow::CheckSave(World(L));
  lua_pushstring(L, block == GameFlow::SaveBlock::None ? "" : SaveBlockText(block));
  return 1;
}

int LastSave(lua_State *L) {
  const int result = GameFlow::LastSaveResult();
  if (result < 0) {
    lua_pushnil(L);
    return 1;
  }
  lua_pushboolean(L, result == 1);
  lua_pushstring(L, result == 1 ? "" : SaveBlockText(GameFlow::LastSaveBlock()));
  return 2;
}

int ReturnPoint(lua_State *L) {
  const HeroSnapshot::Info point = HeroSnapshot::Point();
  // in the order of HeroSnapshot::Result
  static const char *const results[] = {"", "taken", "restored", "moving", "unavailable", "cutscene", "not_moved"};
  lua_createtable(L, 0, 5);
  lua_pushboolean(L, point.taken);
  lua_setfield(L, -2, "taken");
  lua_pushnumber(L, point.time * 24.0f);
  lua_setfield(L, -2, "time");
  lua_pushinteger(L, point.health);
  lua_setfield(L, -2, "health");
  lua_pushinteger(L, point.gold);
  lua_setfield(L, -2, "gold");
  lua_pushstring(L, results[static_cast<int>(HeroSnapshot::LastResult())]);
  lua_setfield(L, -2, "result");
  return 1;
}

void RegisterGame() {
  RegisterSources();
  Bind("camera_scripted", {CameraScripted});
  Bind("camera_back", {nullptr, nullptr, CameraBack});
  Bind("camera_circle", {nullptr, nullptr, CameraCircle});
  Bind("camera_move", {nullptr, nullptr, CameraMove});
  Bind("camera_move_looking_at", {nullptr, nullptr, CameraMoveLookingAt});
  Bind("camera_shake", {nullptr, nullptr, CameraShake});
  Bind("camera_earthquake", {nullptr, nullptr, CameraEarthquake});
  Bind("camera_sees", {nullptr, nullptr, CameraSees});
  Bind("screen_clock", {Clock, SetClock});
  Bind("screen_money_bag", {MoneyBag, SetMoneyBag});
  Bind("screen_minigame_info", {nullptr, nullptr, MiniGameInfo});
  Bind("screen_message", {nullptr, nullptr, Message});
  Bind("screen_title", {nullptr, nullptr, Title});
  Bind("screen_info_message", {nullptr, nullptr, InfoMessage});
  Bind("screen_info_allowed", {InfoAllowed});
  Bind("screen_fade_out", {nullptr, nullptr, FadeOut});
  Bind("screen_fade_in", {nullptr, nullptr, FadeIn});
  Bind("screen_minimap_graphic", {nullptr, nullptr, MinimapGraphic});
  Bind("quests_on_quest", {OnQuest});
  Bind("quests_guild_messages", {GuildMessages, SetGuildMessages});
  Bind("quests_remove_cards", {nullptr, nullptr, RemoveQuestCards});
  Bind("quests_remove_info", {nullptr, nullptr, RemoveQuestInfo});
  Bind("quest_active", {QuestActive});
  Bind("quest_completed", {QuestCompleted});
  Bind("quest_activate", {nullptr, nullptr, Activate});
  Bind("quest_deactivate", {nullptr, nullptr, Deactivate});
  Bind("quest_has_card", {QuestHasCard});
  Bind("quest_complete", {nullptr, nullptr, Complete});
  Bind("quests_active", {nullptr, nullptr, ActiveQuests});
  Bind("quests_activate", {nullptr, nullptr, ActivateByName});
  Bind("quests_deactivate", {nullptr, nullptr, DeactivateByName});
  Bind("timers_create", {nullptr, nullptr, CreateTimer});
  Bind("timer_seconds", {TimerSeconds, SetTimerSeconds});
  Bind("timer_remove", {nullptr, nullptr, RemoveTimer});
  Bind("game_can_save", {CanSaveNow});
  Bind("game_save_blocked", {SaveBlocked});
  Bind("game_last_save", {nullptr, nullptr, LastSave});
  Bind("game_return_point", {nullptr, nullptr, ReturnPoint});
  Bind("game_set_save_point", {nullptr, nullptr, SetSavePoint});
  Bind("game_exit_to_menu", {nullptr, nullptr, ExitToMenu});
  Bind("game_combat_music", {CombatMusic, SetCombatMusic});
  Bind("game_version", {Version});
  Bind("game_api_version", {ApiVersion});
  Bind("cutscene_playing", {CutscenePlaying});
  Bind("cutscene_skippable", {Skippable, SetSkippable});
}

} // namespace Api
