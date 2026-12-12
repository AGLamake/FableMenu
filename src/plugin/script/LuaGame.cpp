#include "LuaGame.h"
#include "LuaGuard.h"
#include "LuaHost.h"
#include "LuaObject.h"
#include "LuaThing.h"
#include "../../fable/GameAccess.h"
#include "../../gui/log.h"
#include "../menu/MenuCommon.h"
#include <Windows.h>

// Left out on purpose: Error (made to stop the game), Pause (waits inside the
// call, use wait()), the on screen message with a colour and the questions,
// whose answer can't be read.
namespace LuaGame {

namespace {

// the script interface of the loaded world, an error without one
CGameScriptInterface *Script(lua_State *L) {
  CWorld *world = Game::World();
  CGameScriptInterface *script = world ? world->GetScriptInterface() : nullptr;
  if (!script)
    luaL_error(L, "%s", GetLang().ReadString("Console", "con_no_world", "there is no world now").c_str());
  return script;
}

// runs the game function; a crash inside it becomes a Lua error. Nothing with a
// destructor may be held by the call itself.
template <typename Call>
void Guarded(lua_State *L, const char *name, Call call) {
  if (LuaGuard::Run([](void *data) { (*static_cast<Call *>(data))(); }, &call))
    return;
  LogError("Lua: game.%s crashed", name);
  luaL_error(L, "%s",
             GetLang()
                 .ReadString("Console", "con_game_crashed",
                             "game call crashed, save into a new slot and restart the game")
                 .c_str());
}

// the game reads text in the code page of Windows, Lua has UTF-8
std::string GameText(lua_State *L, int index) {
  const char *text = luaL_checkstring(L, index);
  wchar_t wide[1024] = {};
  char ansi[1024] = {};
  MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, 1023);
  WideCharToMultiByte(CP_ACP, 0, wide, -1, ansi, 1023, nullptr, nullptr);
  return ansi;
}

float Number(lua_State *L, int index) { return static_cast<float>(luaL_checknumber(L, index)); }
int Int(lua_State *L, int index) { return static_cast<int>(luaL_checkinteger(L, index)); }
int Int(lua_State *L, int index, int min, int max) {
  const lua_Integer value = luaL_checkinteger(L, index);
  luaL_argcheck(L, value >= min && value <= max, index, "out of range");
  return static_cast<int>(value);
}
bool Flag(lua_State *L, int index) {
  luaL_checktype(L, index, LUA_TBOOLEAN);
  return lua_toboolean(L, index) != 0;
}

CVector Vector(lua_State *L, int index) {
  float value[3];
  LuaObject::ReadVector(L, index, "pos", value);
  CVector vector;
  vector.X = value[0];
  vector.Y = value[1];
  vector.Z = value[2];
  return vector;
}

CThing *Village(lua_State *L, int index) {
  CThing *thing = LuaThing::Check(L, index);
  luaL_argcheck(L, thing->HasTC(TCI_VILLAGE), index, "a village expected");
  return thing;
}

// calls without arguments
#define GAME_ACTION(name, method)                                                                                      \
  int name(lua_State *L) {                                                                                             \
    CGameScriptInterface *script = Script(L);                                                                          \
    Guarded(L, #name, [&] { script->method(); });                                                                      \
    return 0;                                                                                                          \
  }
#define GAME_QUESTION(name, method)                                                                                    \
  int name(lua_State *L) {                                                                                             \
    CGameScriptInterface *script = Script(L);                                                                          \
    bool answer = false;                                                                                               \
    Guarded(L, #name, [&] { answer = script->method(); });                                                             \
    lua_pushboolean(L, answer);                                                                                        \
    return 1;                                                                                                          \
  }
#define GAME_SWITCH(name, method)                                                                                      \
  int name(lua_State *L) {                                                                                             \
    const bool on = Flag(L, 1);                                                                                        \
    CGameScriptInterface *script = Script(L);                                                                          \
    Guarded(L, #name, [&] { script->method(on); });                                                                    \
    return 0;                                                                                                          \
  }

GAME_ACTION(ResetCreatureDelay, ResetCreatureCreationDelayFrames)
GAME_ACTION(SheatheWeapons, SheatheHeroWeapons)
GAME_ACTION(RemoveWeapons, RemoveAllHeroWeapons)
GAME_ACTION(ConfiscateItems, ConfiscateAllHeroItems)
GAME_ACTION(ConfiscateWeapons, ConfiscateAllHeroWeapons)
GAME_ACTION(ReturnItems, ReturnAllConfiscatedItemsToHero)
GAME_ACTION(RemoveQuestCards, RemoveAllAvailableQuestCardsFromGuild)
GAME_ACTION(RemoveQuestInfo, RemoveAllQuestInfoElements)
GAME_ACTION(FadeIn, FadeScreenIn)
GAME_ACTION(TeleportFollowers, TeleportAllFollowersToHeroPosition)
GAME_ACTION(ResetToFrontEnd, ResetToFrontEnd)
GAME_ACTION(CameraBack, CameraDefault)

GAME_QUESTION(IsOnQuest, IsHeroOnQuest)
GAME_QUESTION(IsInfoSafe, IsSafeToDisplayGameInfo)
GAME_QUESTION(IsInCutscene, IsInCutscene)
GAME_QUESTION(IsDangerMusic, IsDangerMusicEnabled)
GAME_QUESTION(IsSavingEnabled, IsSavingEnabled)
GAME_QUESTION(IsCameraScripted, IsCameraInScriptedMode)

GAME_SWITCH(SetGuildMasterMessages, SetGuildMasterMessages)
GAME_SWITCH(SetCutsceneSkippable, SetCutsceneSkippable)
GAME_SWITCH(DisplayTime, DisplayTime)
GAME_SWITCH(DisplayMoneyBag, DisplayMoneyBag)
GAME_SWITCH(DangerMusic, EnableDangerMusic)
GAME_SWITCH(SetTeenager, SetHeroAsTeenager)

#undef GAME_ACTION
#undef GAME_QUESTION
#undef GAME_SWITCH

int RegisterTimer(lua_State *L) {
  CGameScriptInterface *script = Script(L);
  int timer = 0;
  Guarded(L, "register_timer", [&] { timer = script->RegisterTimer(); });
  lua_pushinteger(L, timer);
  return 1;
}

int DeregisterTimer(lua_State *L) {
  const int timer = Int(L, 1);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "deregister_timer", [&] { script->DeregisterTimer(timer); });
  return 0;
}

int SetTimer(lua_State *L) {
  const int timer = Int(L, 1);
  const int seconds = Int(L, 2);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_timer", [&] { script->SetTimer(timer, seconds); });
  return 0;
}

int GetTimer(lua_State *L) {
  const int timer = Int(L, 1);
  CGameScriptInterface *script = Script(L);
  int seconds = 0;
  Guarded(L, "get_timer", [&] { seconds = script->GetTimer(timer); });
  lua_pushinteger(L, seconds);
  return 1;
}

int SetCreatureDelay(lua_State *L) {
  const int frames = Int(L, 1, 0, 100000);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_creature_creation_delay", [&] { script->SetCreatureCreationDelayFrames(frames); });
  return 0;
}

int Message(lua_State *L) {
  const std::string text = GameText(L, 1);
  const float seconds = static_cast<float>(luaL_optnumber(L, 2, 3.0));
  CGameScriptInterface *script = Script(L);
  CCharString message(const_cast<char *>(text.c_str()));
  Guarded(L, "message", [&] { script->ShowOnScreenMessage(&message, seconds); });
  return 0;
}

int Title(lua_State *L) {
  const std::string text = GameText(L, 1);
  const float seconds = static_cast<float>(luaL_optnumber(L, 2, 3.0));
  CGameScriptInterface *script = Script(L);
  CCharString message(const_cast<char *>(text.c_str()));
  Guarded(L, "title", [&] { script->AddScreenTitleMessage(&message, seconds, nullptr); });
  return 0;
}

int ShowInfo(lua_State *L) {
  const std::string text = GameText(L, 1);
  CGameScriptInterface *script = Script(L);
  CCharString tag(const_cast<char *>(text.c_str()));
  Guarded(L, "show_info", [&] { script->DisplayGameInfo(&tag); });
  return 0;
}

int ConfiscateItem(lua_State *L) {
  const std::string text = GameText(L, 1);
  CGameScriptInterface *script = Script(L);
  CCharString name(const_cast<char *>(text.c_str()));
  Guarded(L, "confiscate_item", [&] { script->ConfiscateItemsOfTypeFromHero(&name); });
  return 0;
}

int CreateExperienceOrb(lua_State *L) {
  const CVector position = Vector(L, 1);
  const long experience = Int(L, 2, 0, 100000000);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "create_experience_orb", [&] { script->CreateExperienceOrb(position, experience); });
  return 0;
}

int SetKillable(lua_State *L) {
  CThing *thing = LuaThing::Check(L, 1);
  const bool killable = Flag(L, 2);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_killable", [&] { script->EntitySetAsKillable(thing, killable); });
  return 0;
}

int Opinion(lua_State *L) {
  CThing *thing = LuaThing::Check(L, 1);
  const EOpinion kind = static_cast<EOpinion>(Int(L, 2, 0, OPINION_LAST - 1));
  CGameScriptInterface *script = Script(L);
  float value = 0;
  Guarded(L, "opinion", [&] { value = script->EntityGetOpinionOfPlayer(thing, kind); });
  lua_pushnumber(L, value);
  return 1;
}

int Attitude(lua_State *L) {
  CThing *thing = LuaThing::Check(L, 1);
  CGameScriptInterface *script = Script(L);
  int attitude = 0;
  Guarded(L, "attitude", [&] { attitude = script->EntityGetOpinionAttitudeToPlayer(thing); });
  lua_pushinteger(L, attitude);
  return 1;
}

int AttitudeName(lua_State *L) {
  CThing *thing = LuaThing::Check(L, 1);
  CGameScriptInterface *script = Script(L);
  CCharString result;
  Guarded(L, "attitude_name", [&] { script->EntityGetOpinionAttitudeToPlayerAsString(thing, &result); });
  const char *name = result.GetStringData();
  lua_pushstring(L, name ? name : "");
  return 1;
}

int PostDeed(lua_State *L) {
  CThing *doer = LuaThing::Check(L, 1);
  const EOpinionDeedType deed =
      static_cast<EOpinionDeedType>(Int(L, 2, 1, OPINION_DEED_TYPE_RECEIVE_GIFT_OFFENSIVE));
  CThing *recipient = LuaThing::Check(L, 3);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "post_deed", [&] { script->EntityPostOpinionDeedToRecipient(doer, deed, recipient); });
  return 0;
}

int SetVillageAttitude(lua_State *L) {
  CThing *village = Village(L, 1);
  const EScriptVillageAttitude attitude =
      static_cast<EScriptVillageAttitude>(Int(L, 2, VILLAGE_ATTITUDE_NEUTRAL, VILLAGE_ATTITUDE_FRIENDLY));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_village_attitude", [&] { script->SetVillageAttitude(village, attitude); });
  return 0;
}

int RepopulateVillage(lua_State *L) {
  CThing *village = Village(L, 1);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "repopulate_village", [&] { script->RepopulateVillage(village); });
  return 0;
}

int DisplayMiniGame(lua_State *L) {
  const bool on = Flag(L, 1);
  const EMiniGameType type = static_cast<EMiniGameType>(Int(L, 2, MINIGAME_NONE, MINIGAME_ORACLE));
  CGameScriptInterface *script = Script(L);
  Guarded(L, "display_minigame_info", [&] { script->DisplayMiniGameInfo(on, type); });
  return 0;
}

int FadeOut(lua_State *L) {
  const float fadeIn = Number(L, 1);
  const float fadeOut = Number(L, 2);
  CGameScriptInterface *script = Script(L);
  bool done = false;
  Guarded(L, "fade_out",
          [&] { done = script->FadeScreenOut(fadeIn, fadeOut, CRGBAColour(0, 0, 0, 255)); });
  lua_pushboolean(L, done);
  return 1;
}

int FastForwardTime(lua_State *L) {
  const float hour = Number(L, 1);
  const float seconds = Number(L, 2);
  // the game counts the hour down to the day with a loop
  luaL_argcheck(L, hour >= 0 && hour <= 24, 1, "an hour from 0 to 24 expected");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "fast_forward_time", [&] { script->FastForwardTimeTo(hour, seconds); });
  return 0;
}

int SetSaveMarker(lua_State *L) {
  const CVector position = Vector(L, 1);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_save_marker", [&] { script->SetSaveGameMarkerPos(&position); });
  return 0;
}

int SetGuildSeal(lua_State *L) {
  const CVector position = Vector(L, 1);
  const float angle = Number(L, 2);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_guild_seal", [&] { script->SetGuildSealRecallLocation(&position, angle); });
  return 0;
}

int GuildSeal(lua_State *L) {
  CGameScriptInterface *script = Script(L);
  CVector position = {};
  float angle = 0;
  Guarded(L, "guild_seal", [&] {
    script->GetGuildSealRecallPos(&position);
    angle = script->GetGuildSealRecallAngleXY();
  });
  LuaObject::PushVector(L, position.X, position.Y, position.Z);
  lua_pushnumber(L, angle);
  return 2;
}

int MiniMapGraphic(lua_State *L) {
  const std::string text = GameText(L, 1);
  CGameScriptInterface *script = Script(L);
  CCharString name(const_cast<char *>(text.c_str()));
  int graphic = 0;
  Guarded(L, "minimap_graphic", [&] { graphic = script->GetMiniMapGraphic(&name); });
  lua_pushinteger(L, graphic);
  return 1;
}

int CameraCircle(lua_State *L) {
  const CVector center = Vector(L, 1);
  const CVector dolly = Vector(L, 2);
  const float seconds = Number(L, 3);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_circle", [&] { script->CameraCircleAroundPos(&center, &dolly, seconds); });
  return 0;
}

int CameraMove(lua_State *L) {
  const CVector from = Vector(L, 1);
  const CVector to = Vector(L, 2);
  const float seconds = Number(L, 3);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_move", [&] { script->CameraMoveToPosAndLookAtPos(&from, &to, seconds); });
  return 0;
}

int CameraMoveLookingAt(lua_State *L) {
  const CVector start = Vector(L, 1);
  const CVector end = Vector(L, 2);
  const CVector look = Vector(L, 3);
  const float seconds = Number(L, 4);
  const float fov = Number(L, 5);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_move_looking_at",
          [&] { script->CameraMoveBetweenLookingAt(&start, &end, &look, seconds, fov); });
  return 0;
}

int IsOnScreen(lua_State *L) {
  const CVector position = Vector(L, 1);
  CGameScriptInterface *script = Script(L);
  bool visible = false;
  Guarded(L, "is_on_screen", [&] { visible = script->IsCameraPosOnScreen(&position); });
  lua_pushboolean(L, visible);
  return 1;
}

int CameraEarthquake(lua_State *L) {
  const CVector position = Vector(L, 1);
  const float intensity = Number(L, 2);
  const float duration = Number(L, 3);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_earthquake", [&] { script->CameraEarthquakeIntensityAtPos(&position, intensity, duration); });
  return 0;
}

int CameraShake(lua_State *L) {
  const float intensity = Number(L, 1);
  const float duration = Number(L, 2);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "camera_shake", [&] { script->CameraShake(intensity, duration); });
  return 0;
}

int GiveRenown(lua_State *L) {
  const int points = Int(L, 1);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "give_renown", [&] { script->GiveHeroRenownPoints(points); });
  return 0;
}

int SetAge(lua_State *L) {
  const float age = Number(L, 1);
  luaL_argcheck(L, age > 0, 1, "above zero expected");
  CGameScriptInterface *script = Script(L);
  Guarded(L, "set_age", [&] { script->SetHeroAge(age); });
  return 0;
}

int GiveMorality(lua_State *L) {
  const float share = Number(L, 1);
  CGameScriptInterface *script = Script(L);
  Guarded(L, "give_morality", [&] { script->GiveHeroMorality(share); });
  return 0;
}

struct Entry {
  const char *name;
  lua_CFunction function;
  const char *help;
};

#define GAME_ENTRY(name, function) {name, function, "game." name}
const Entry entries[] = {
    GAME_ENTRY("register_timer", RegisterTimer),
    GAME_ENTRY("deregister_timer", DeregisterTimer),
    GAME_ENTRY("set_timer", SetTimer),
    GAME_ENTRY("get_timer", GetTimer),
    GAME_ENTRY("set_creature_creation_delay", SetCreatureDelay),
    GAME_ENTRY("reset_creature_creation_delay", ResetCreatureDelay),
    GAME_ENTRY("message", Message),
    GAME_ENTRY("title", Title),
    GAME_ENTRY("show_info", ShowInfo),
    GAME_ENTRY("is_info_safe", IsInfoSafe),
    GAME_ENTRY("sheathe_weapons", SheatheWeapons),
    GAME_ENTRY("remove_all_weapons", RemoveWeapons),
    GAME_ENTRY("confiscate_items", ConfiscateItems),
    GAME_ENTRY("confiscate_weapons", ConfiscateWeapons),
    GAME_ENTRY("confiscate_item", ConfiscateItem),
    GAME_ENTRY("return_items", ReturnItems),
    GAME_ENTRY("is_on_quest", IsOnQuest),
    GAME_ENTRY("create_experience_orb", CreateExperienceOrb),
    GAME_ENTRY("set_killable", SetKillable),
    GAME_ENTRY("opinion", Opinion),
    GAME_ENTRY("attitude", Attitude),
    GAME_ENTRY("attitude_name", AttitudeName),
    GAME_ENTRY("post_deed", PostDeed),
    GAME_ENTRY("set_village_attitude", SetVillageAttitude),
    GAME_ENTRY("repopulate_village", RepopulateVillage),
    GAME_ENTRY("set_guild_master_messages", SetGuildMasterMessages),
    GAME_ENTRY("remove_quest_cards", RemoveQuestCards),
    GAME_ENTRY("remove_quest_info", RemoveQuestInfo),
    GAME_ENTRY("display_time", DisplayTime),
    GAME_ENTRY("display_money_bag", DisplayMoneyBag),
    GAME_ENTRY("display_minigame_info", DisplayMiniGame),
    GAME_ENTRY("is_in_cutscene", IsInCutscene),
    GAME_ENTRY("set_cutscene_skippable", SetCutsceneSkippable),
    GAME_ENTRY("fade_out", FadeOut),
    GAME_ENTRY("fade_in", FadeIn),
    GAME_ENTRY("fast_forward_time", FastForwardTime),
    GAME_ENTRY("danger_music", DangerMusic),
    GAME_ENTRY("is_danger_music", IsDangerMusic),
    GAME_ENTRY("set_save_marker", SetSaveMarker),
    GAME_ENTRY("is_saving_enabled", IsSavingEnabled),
    GAME_ENTRY("set_guild_seal", SetGuildSeal),
    GAME_ENTRY("guild_seal", GuildSeal),
    GAME_ENTRY("teleport_followers", TeleportFollowers),
    GAME_ENTRY("minimap_graphic", MiniMapGraphic),
    GAME_ENTRY("reset_to_front_end", ResetToFrontEnd),
    GAME_ENTRY("camera_circle", CameraCircle),
    GAME_ENTRY("camera_move", CameraMove),
    GAME_ENTRY("camera_move_looking_at", CameraMoveLookingAt),
    GAME_ENTRY("camera_default", CameraBack),
    GAME_ENTRY("is_camera_scripted", IsCameraScripted),
    GAME_ENTRY("is_on_screen", IsOnScreen),
    GAME_ENTRY("camera_earthquake", CameraEarthquake),
    GAME_ENTRY("camera_shake", CameraShake),
    GAME_ENTRY("give_renown", GiveRenown),
    GAME_ENTRY("set_age", SetAge),
    GAME_ENTRY("set_teenager", SetTeenager),
    GAME_ENTRY("give_morality", GiveMorality),
};
#undef GAME_ENTRY

} // namespace

void Register() {
  for (const Entry &entry : entries)
    LuaHost::Register("game", entry.name, entry.function, entry.help);
}

} // namespace LuaGame
