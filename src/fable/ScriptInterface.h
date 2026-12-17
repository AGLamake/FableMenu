#pragma once
#include "Thing.h"

class C2DVector
{
public:
	float X, Y;
	C2DVector(void) {}
	C2DVector(float a, float b)
	{
		X = a;
		Y = b;
	}
};

enum EMiniGameType
{
	MINIGAME_NONE,
	MINIGAME_FISHING,
	MINIGAME_DIGGING,
    MINIGAME_PICKPOCKET,
	MINIGAME_PICKLOCK,
	MINIGAME_STEAL,
	MINIGAME_TROPHY,
	MINIGAME_ORACLE
};

enum EOpinion
{
	OPINION_MORALITY,
	OPINION_RENOWN,
	OPINION_SCARINESS,
	OPINION_AGREEABLENESS,
	OPINION_ATTRACTIVENESS,
	OPINION_LAST
};

// values used by the menu, the full list is longer
enum EOpinionDeedType
{
	OPINION_DEED_TYPE_NONE = 0,
	OPINION_DEED_TYPE_EXPRESSION_HEROIC_STANCE = 12,
	OPINION_DEED_TYPE_EXPRESSION_FLIRT = 13,
	OPINION_DEED_TYPE_EXPRESSION_APOLOGY_NO_CRIME = 14,
	OPINION_DEED_TYPE_EXPRESSION_SNEER = 15,
	OPINION_DEED_TYPE_EXPRESSION_MIDDLE_FINGER = 19,
	OPINION_DEED_TYPE_EXPRESSION_THANKS = 26,
	OPINION_DEED_TYPE_EXPRESSION_THREATEN_SMALL = 40,
	OPINION_DEED_TYPE_EXPRESSION_THREATEN_LARGE = 41,
	OPINION_DEED_TYPE_SCRIPT_ACTION_ANNOYING_SMALL = 42,
	OPINION_DEED_TYPE_SCRIPT_ACTION_ANNOYING_LARGE = 43,
	OPINION_DEED_TYPE_SCRIPT_ACTION_NICE_SMALL = 44,
	OPINION_DEED_TYPE_SCRIPT_ACTION_NICE_LARGE = 45,
	OPINION_DEED_TYPE_RECEIVE_GIFT_ROMANTIC = 60,
	OPINION_DEED_TYPE_RECEIVE_GIFT_FRIENDLY = 61,
	OPINION_DEED_TYPE_RECEIVE_GIFT_OFFENSIVE = 62,
};

enum EOpinionAttitudeType
{
	OPINION_ATTITUDE_TYPE_NONE,
	OPINION_ATTITUDE_TYPE_RESPECT,
	OPINION_ATTITUDE_TYPE_AWE,
	OPINION_ATTITUDE_TYPE_DISDAIN,
	OPINION_ATTITUDE_TYPE_FEAR,
	OPINION_ATTITUDE_TYPE_FRIENDLINESS,
	OPINION_ATTITUDE_TYPE_WORSHIP,
	OPINION_ATTITUDE_TYPE_RIDICULOUS,
	OPINION_ATTITUDE_TYPE_OFFENSIVE,
	OPINION_ATTITUDE_TYPE_AGREEABLE,
	OPINION_ATTITUDE_TYPE_UGLY,
	OPINION_ATTITUDE_TYPE_ATTRACTED,
	OPINION_ATTITUDE_TYPE_LOVE,
	OPINION_ATTITUDE_TYPE_WIFE_LOVE,
	OPINION_ATTITUDE_TYPE_WIFE_LIKE,
	OPINION_ATTITUDE_TYPE_WIFE_NEUTRAL,
	OPINION_ATTITUDE_TYPE_WIFE_DISLIKE,
	OPINION_ATTITUDE_TYPE_WIFE_HATE,
	OPINION_ATTITUDE_TYPE_LAST
};

enum EScriptVillageAttitude
{
	VILLAGE_ATTITUDE_NEUTRAL,
	VILLAGE_ATTITUDE_HOSTILE,
	VILLAGE_ATTITUDE_FRIENDLY
};

class CGameScriptInterface {
public:
	void Error(CCharString* assrt, CCharString* msg, CCharString* file, const CWideString* line);
	int RegisterTimer();
	void DeregisterTimer(int timer_index);
	void SetTimer(int timer_index, int seconds);
	int GetTimer(int timer_index);
	void SetCreatureCreationDelayFrames(int frames);
	void ResetCreatureCreationDelayFrames();
	void ShowOnScreenMessage(const C2DVector* screen_pos, CCharString* message, const CRGBAColour colour, const CCharString* font_name);
	void ShowOnScreenMessage(CCharString* message, CCharString* button_1_response, CCharString* button_2_response, float display_time);
	void ShowOnScreenMessage(CCharString* message, float display_time);
	void AddScreenTitleMessage(CCharString* message, float display_time, CTCRegionDisplay* info_display);
	void GiveHeroYesNoQuestion(CCharString* message, CCharString* button_1_response, CCharString* button_2_response, CCharString* button_3_response, bool wait_before_asking);
	void DisplayGameInfo(CCharString* text_tag);
	bool IsSafeToDisplayGameInfo();
	void SheatheHeroWeapons();
	void RemoveAllHeroWeapons();
	void ConfiscateAllHeroItems();
	void ConfiscateAllHeroWeapons();
	void ConfiscateItemsOfTypeFromHero(CCharString* item_name);
	void ReturnAllConfiscatedItemsToHero();
	bool IsHeroOnQuest();
	// the orb the hero collects, worth that much experience
	void CreateExperienceOrb(const CVector& position, long experience);
	void EntitySetAsKillable(CThing* thing, bool killable);
	float EntityGetOpinionOfPlayer(CThing* thing, EOpinion opinion);
	EOpinionAttitudeType EntityGetOpinionAttitudeToPlayer(CThing* thing);
	void EntityGetOpinionAttitudeToPlayerAsString(CThing* thing, CCharString* result);
	// the hero (doer) does the deed to the recipient
	void EntityPostOpinionDeedToRecipient(CThing* doer, EOpinionDeedType deed, CThing* recipient);
	// village is the thing that owns the village component
	void SetVillageAttitude(CThing* village, EScriptVillageAttitude attitude);
	// the name of the region the hero is in, as in FinalAlbion.wld, empty if none
	const CCharString* GetRegionName();
	void RepopulateVillage(CThing* village);
	void SetGuildMasterMessages(bool state);
	void RemoveAllAvailableQuestCardsFromGuild();
	void RemoveAllQuestInfoElements();
	void DisplayTime(bool display);
	void DisplayMoneyBag(bool display);
	void DisplayMiniGameInfo(bool display, EMiniGameType type);
	void Pause(float seconds);
	bool IsInCutscene();
	void SetCutsceneSkippable(bool state);
	bool FadeScreenOut(float fade_in, float fade_out, CRGBAColour to_colour);
	void FadeScreenIn();
	void FastForwardTimeTo(float time, float seconds_to_take);
	void EnableDangerMusic(bool enable);
	bool IsDangerMusicEnabled();
	void SetSaveGameMarkerPos(const CVector* pos);
	bool IsSavingEnabled();
	void SetGuildSealRecallLocation(const CVector* pos, float angle_xy);
	CVector* GetGuildSealRecallPos(CVector* result);
	float GetGuildSealRecallAngleXY();
	void TeleportAllFollowersToHeroPosition();
	// loads the other region for the hero; nothing outside every region
	void EntityTeleportToPosition(CThing* thing, const CVector* pos, float angle);
	int GetMiniMapGraphic(const CCharString* name);
	void ResetToFrontEnd();
	void CameraCircleAroundPos(const CVector* spos, const CVector* dolly, float time_for_360);
	void CameraMoveToPosAndLookAtPos(const CVector* from_pos, const CVector* to_pos, float no_seconds_movement);
	void CameraMoveBetweenLookingAt(const CVector* start_pos, const CVector* end_pos, const CVector* look_at_pos, float num_secs, float fov);
	bool IsCameraInScriptedMode();
	// back to the camera behind the hero
	void CameraDefault();
	bool IsCameraPosOnScreen(const CVector* pos);
	void CameraEarthquakeIntensityAtPos(const CVector* pos, float intensity, float duration);
	void CameraShake(float intensity, float duration);
	void GiveHeroRenownPoints(int points);
	void SetHeroAge(float age);
	void SetHeroAsTeenager(bool teenager);
	void GiveHeroMorality(float amount);
};