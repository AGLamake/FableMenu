#pragma once

class CTCChest
{
public:
	void Open();
	void Close();
	bool IsOpen() const { return reinterpret_cast<const unsigned char*>(this)[0x30] != 0; }
};