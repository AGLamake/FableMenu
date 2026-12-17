#pragma once
#include "FCore.h"

#include "ThingComponents/Base.h"
#include "ThingComponents/HeroStats.h"
#include "ThingComponents/CreatureModeManager.h"
#include "ThingComponents/PhysicsBase.h"
#include "ThingComponents/ParticleEmitter.h"
#include "ThingComponents/Hero.h"
#include "ThingComponents/HeroMorph.h"
#include "ThingComponents/Combat.h"
#include "ThingComponents/Wife.h"
#include "ThingComponents/Followed.h"
#include "ThingComponents/RegionFollower.h"
#include "ThingComponents/CreatureAI.h"
#include "ThingComponents/AIScratchPad.h"
#include "ThingComponents/HeroOpinionDeedLog.h"
#include "ThingComponents/Village.h"
#include "ThingComponents/VillageMember.h"
#include "ThingComponents/ActionUse.h"
#include "ThingComponents/GraphicAppearance.h"
#include "ThingComponents/InventoryClothing.h"
#include "ThingComponents/Carrying.h"
#include "ThingComponents/Enemy.h"
#include "ThingComponents/QuestCard.h"
#include "ThingComponents/ScriptedControl.h"
#include "ThingComponents/Haste.h"
#include "ThingComponents/ThingOwner.h"
#include "ThingComponents/OwnedEntity.h"
#include "ThingComponents/BuyableHouse.h"
#include "ThingComponents/Door.h"
#include "ThingComponents/InventoryItem.h"
#include "ThingComponents/Light.h"
#include "ThingComponents/InventoryAbilities.h"
#include "ThingComponents/InventoryBase.h"
#include "ThingComponents/Weapon.h"
#include "ThingComponents/ObjectAugmentations.h"
#include "ThingComponents/HeroReceiveItems.h"
#include "ThingComponents/Look.h"
#include "ThingComponents/Chest.h"
#include "ThingComponents/Teleporter.h"
#include "ThingComponents/Bed.h"

#include "Creature.h"

enum eMovementTypes {
    ST_SLOW_WALK,
    ST_WALK,
    ST_JOG,
    ST_RUN,
    ST_SPRINT,
    STANDARD_FLY,
    TOTAL_MOVEMENT_TYPES
};

class CTCRegionDisplay;
class CThingSearchTools;
class CWorldMap;
class CPlayer;
class CThingManager;

class CThing {
public:
    char pad[0xB0];
    float m_fMaxHealth;
    float m_fHealth;

    static CThingManager* GetCurrentThingManager();
    const CPlayer* PeekPlayer();
    CTCBase* GetTC(ETCInterfaceType id);
    CTCBase* AddTC(CCharString* name, int voverride, int pparams_base);
    bool HasTC(ETCInterfaceType id);
    void RemoveTC(ETCInterfaceType id);
    // null if the thing has no physics
    CVector* GetPosition();
    static int GetThingID(char* name);
    ECreatureType GetCreatureType();
    static CWorldMap* GetWorldMap();
    CDefString GetDefName();
    int GetDefIndex() const;
    bool HasDefinition() const;
    ECreatureProperty GetCreatureProperty();
    CThingSearchTools* GetThingSearchTools();

    void LockAllDoors(bool lock, bool avoid_hero);
    // the three below only for one that is a building
    bool IsBuilding() const;
    // the village leaves the doors of such a building alone
    bool GetOverrideAutomaticLocking() const { return (reinterpret_cast<const unsigned char *>(this)[0xD4] & 1) != 0; }
    void SetOverrideAutomaticLocking(bool on);
    // somebody keeps its doors open for now
    bool IsForcedOpen() const { return *reinterpret_cast<const int *>(reinterpret_cast<const char *>(this) + 0xD0) != 0; }
    void Kill(bool perform);
    bool CanBeKilled() const;
    // creatures only; false if this Fable.exe differs
    static bool CanSetExperienceOrbs();
    bool LeavesExperienceOrbs() const;
    void SetLeavesExperienceOrbs(bool leave);
    bool isThingAlive();
    void SetInLimbo(bool on);
    // hidden with SetInLimbo
    bool IsInLimbo() const { return (reinterpret_cast<const unsigned char *>(this)[0x91] & 0x20) != 0; }
    bool IsChild();
    void SetNewBrain(int brain_def);
    int GetActionID();
    void ClearQueuedActions();
    void FinishCurrentAction();
    bool SetCurrentAction(CTCBase* action);
    bool IsFreeToPerformAction(CTCBase* action);
    bool HasPrecedingAction();
    void LearnAbility(EHeroAbility ability, bool learn, int quick_access_slot, bool silent);
    void LearnExpression(CCharString* expression_name, int quick_access_slot, bool silent);
    bool IsExpressionAvailable(CCharString* expression_name);
};

int GetThingID(char* name);

// Offsets as in the Steam Fable.exe (CGameScriptInterface::EntitySetMaxHealth)
static_assert(offsetof(CThing, m_fMaxHealth) == 0xB0, "CThing layout");
static_assert(offsetof(CThing, m_fHealth) == 0xB4, "CThing layout");

CThing* __fastcall CreateThing(int id, CVector* pos, int plr, int unk, int unk2, char* name);
CThing* __fastcall CreateCreature(int id, CVector* pos, int plr);


class CThingManager {

};