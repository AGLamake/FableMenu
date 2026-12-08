#pragma once

class CTCTeleporter
{
public:
	char pad[0x10];
	bool m_bActive;

	void SetAsActive(bool active);
};
