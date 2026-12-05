#pragma once

namespace HUD {
	bool __fastcall Display(int ptr);
}

class CThing;

class CMiniMap {
public:
	void AddMarker(CThing* thing, int graphic);
	void RemoveMarker(CThing* thing);
};

class CHUD {
public:
	char pad[0x290];
	bool m_bDisplay;
	bool m_unk;
	bool m_bShowTimer;
	bool m_bShowMoney;
	bool m_unk2;
	float m_fTransparency;

	CMiniMap* GetMiniMap();
};


CHUD* GetHud();