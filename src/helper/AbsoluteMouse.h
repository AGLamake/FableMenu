#pragma once
#include <Windows.h>

// Remote access, virtual machines and tablets move the cursor to absolute positions. DirectInput
// turns that into huge moves and putting the cursor back in the middle makes the
// camera run away, so the movement is taken from the Windows cursor instead.
namespace AbsoluteMouse {

// Cursor movement since the previous call on the same tracker
struct Tracker {
	POINT last = {};
	bool valid = false;

	void Take(long &x, long &y);
};

// Replaces the game's DirectInput mouse movement
void Install();

// Everything the game was given so far, the moves its own camera turns by.
// Read by whoever likes, a reader keeps what it has seen
void Given(long &x, long &y);

}
