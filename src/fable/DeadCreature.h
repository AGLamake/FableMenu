#pragma once
#include <cstdint>

inline bool IsVisibleDeadCreature(uint32_t typeFlags, uint8_t state)
{
    // Matches the game's CThingDeadCreature search filter.
    return (typeFlags & 0x87) == 0x87 && (state & 0x2d) == 0x0c;
}
