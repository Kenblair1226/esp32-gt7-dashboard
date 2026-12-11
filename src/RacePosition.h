#pragma once

#include <stdint.h>
#include <stdio.h>

// Pre-start grid slot. GT7 writes -1 to RaceStartPosition (0x84) and
// preRaceNumCars (0x86) once the race starts, and it does not provide a
// live running position.
inline void formatRaceStartPosition(
    int16_t startPosition,
    int16_t numCars,
    char *out,
    size_t outSize)
{
    if (out == nullptr || outSize == 0)
        return;
    if (startPosition < 0 || numCars < 0)
    {
        snprintf(out, outSize, "--");
        return;
    }
    snprintf(
        out,
        outSize,
        "%d/%d",
        static_cast<int>(startPosition),
        static_cast<int>(numCars));
}
