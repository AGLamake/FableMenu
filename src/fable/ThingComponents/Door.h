#pragma once

class CThing;

class CTCDoor {
public:
	// only for a thing with TCI_ANIMATION, the game takes it for granted
	void Open(bool set_physics_mesh);
};