#include "RacePosition.h"

#include <assert.h>
#include <string.h>

static void expect(int16_t startPosition, int16_t numCars, const char *text)
{
    char buffer[16];
    formatRaceStartPosition(startPosition, numCars, buffer, sizeof(buffer));
    assert(strcmp(buffer, text) == 0);
}

int main()
{
    expect(3, 16, "3/16");
    expect(1, 1, "1/1");
    expect(20, 20, "20/20");
    expect(0, 16, "0/16");
    expect(-1, 16, "--");
    expect(3, -1, "--");
    expect(-1, -1, "--");
    expect(-2, 8, "--");
    expect(4, -2, "--");

    char tiny[2] = {'x', 'y'};
    formatRaceStartPosition(3, 16, tiny, 0);
    assert(tiny[0] == 'x');
    formatRaceStartPosition(3, 16, nullptr, 8);
    formatRaceStartPosition(-1, 16, tiny, sizeof(tiny));
    assert(strcmp(tiny, "-") == 0);
    return 0;
}
