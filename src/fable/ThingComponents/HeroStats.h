#pragma once
#include "Base.h"
#include "../FCore.h"

enum EHeroTrainingStatus
{
    TRAINING_STATUS_GRADUATED,
    TRAINING_STATUS_APPRENTICE,
    TRAINING_STATUS_BOY
};

class CTCHeroStats {
public:
    char pad[0x28];
    int m_nMorality;
    bool m_bMoralityChangeEnabled;
    char _pad[0x1];
    float m_fAge;
    float m_fSunTan;
    float m_fFatness;
    int m_nMoney;
    int m_nMaxMoney;
    int m_nConfiscatedMoney;
    int m_nTotalMoneyEarned;
    int m_nTotalMoneySpent;
    int m_nRewardMoney;
    int m_RentMoney;
    int m_nStamina;
    int m_nMaxStamina;
    int m_nFramesUntilStaminaRefills;
    int m_nFramesUntilHealthRefills;
    int m_nScriptOverridePreventStaminaRefill;
    int m_nFramesUntilFatnessReduces;
    int m_nRenownLevel;
    int m_nRenownMaxLevel;
    int m_nRenownPointsInLevel;
    int m_nRenownTotal;
    float m_fAgreeableness;
    float m_fInherentAttractiveness;
    float m_fInherentScariness;
    float m_fExtraMaxHealth;
    float m_fExtraMaxStamina;
    int m_nFramesLeftForSpeedMultiplier;
    float m_fMaximumMultiplier;
    float m_fAttractiveness;
    float m_fScariness;
    float m_fAppearanceGoodstrength;
    float m_fSoundRadiusMultiplier;
    float m_fVisibilityMultiplier;
    int m_nFrameUpdatedClothingStats;
    int m_nFrameUpdatedTattooStats;
    int m_nNumFailedAQuest;
    int m_nNumCompletedAQuest;
    int m_nNumCompletedACoreQuest;
    int m_nNumCompletedAFeatQuest;
    int m_nNumCompletedAnOptionalQuest;
    int m_nNumBoastsTaken;
    int m_nNumBoastsCompleted;
    int m_nNumMountedTrophies;
    int m_nNumTrophyGamePlayed;
    int m_nBestTrophyWitnesses;
    int m_nNumberOfShopsOwned;
    int m_nNumberOfHousesOwned;
    int m_nNumberOfBuildingsRented;
    int m_nNumberOfVomits;
    int m_nNumberOfDrinks;
    int m_nNumberOfCrimes;
    int m_nNumberOfCrimesOfMurder;
    int m_nTotalFine;
    int m_nFinePaid;
    int m_nTimesThrownOut;
    int m_nTotalBribeAmount;
    int m_nNumTeleports;
    float m_fMaxChickenThrow;
    int m_nTrainingStatus;
    // three std::vector<long> of the game, 12 bytes each; not read by the menu
    char m_vectors[3 * 12];
    int m_nTotalSpentExperience;
    int m_nNumLoversAcquired;
    int m_nNumWeddings;
    int m_nNumSpousesMurdered;
    int m_nNumSpousesDied;
    int m_nNumDivorces;
    int m_nNumSex;
    bool m_bHadScriptedSex;
    bool m_bHadScriptedGaySex;

    void CheckForNewExpressions();
    void ForceRenownLevelTo(int level);
    int GetMoralityMax();

    // The fields sit past the part of the layout mapped above (Steam Fable.exe:
    // CTCHeroStats::Drink, SoberUp, ProcessDrunkenness), so they are read by offset
    float GetDrunkenness();
    float GetMaxDrunkenness();
    void SetDrunkenness(float level);
};

// Offsets as in the Steam Fable.exe (checked in CTCHeroStats::SetMoney, the
// constructor and the stats readers); the game's containers are 12 bytes
static_assert(offsetof(CTCHeroStats, m_nMorality) == 0x28, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_fAge) == 0x30, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_nMoney) == 0x3C, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_nStamina) == 0x58, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_nRenownLevel) == 0x70, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_nTrainingStatus) == 0x114, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_nNumSex) == 0x154, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_bHadScriptedSex) == 0x158, "CTCHeroStats layout");
static_assert(offsetof(CTCHeroStats, m_bHadScriptedGaySex) == 0x159, "CTCHeroStats layout");