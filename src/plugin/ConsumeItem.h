#pragma once

class CThing;

// Eating or drinking an item at once, without the hero's animation
namespace ConsumeItem {

// Makes the object and applies it as the game does when the hero finishes
// using it. False if the object is not food or a potion.
bool Use(CThing *hero, const char *object);

}
