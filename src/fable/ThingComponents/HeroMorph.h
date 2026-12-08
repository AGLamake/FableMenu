#pragma once

class CTCHeroMorph {
public:
	char pad[0x1C];
	// tattoo card definitions, std::vector<CDefPointer<CThingBaseDef const>>
	const void** m_pTattoosBegin;
	const void** m_pTattoosEnd;
	char pad2[0x19];
	bool m_bUpdate;
	float m_fStrength;
	float m_fBerserk;
	float m_fWill;
	float m_fSkill;
	float m_fAge;
	float m_fAlign;
	float m_fFat;
	float m_fUnk;
	bool  m_bKid;

	void AddTatoo(int tatoo_def_index);
	bool HasAnyTatoos();
	void RemoveAllTatoos();
};