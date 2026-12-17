#pragma once

class CThing;

class CTCDoor {
public:
	// only for a thing with TCI_ANIMATION, the game takes it for granted
	void Open(bool set_physics_mesh);
	void Close();
	// false for the doors the game never locks
	bool IsLockableByOwner();
	// opened and closed by the game's logic, not by someone coming up to it
	bool IsScriptTriggered() const;
	// what the logic wants of it now, closed is how the game locks
	bool WantsOpen() const;
};