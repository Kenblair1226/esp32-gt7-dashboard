#include "GT7DerivedMetrics.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// GT7DeltaTracker records one point every fifth sample.
static void storePoint(GT7DeltaTracker &tracker, float x, uint32_t lapTimeMs)
{
    for (int sample = 0; sample < 5; ++sample)
        tracker.sample(x, 0.0f, 1.0f, lapTimeMs);
}

static void feedPoint(
    GT7LapDeltaSession &session,
    GT7DeltaTracker &tracker,
    int16_t lapCount,
    int32_t currentLapMs,
    int32_t lastLapMs,
    int32_t bestLapMs,
    float x)
{
    for (int sample = 0; sample < 5; ++sample)
    {
        session.onPacket(
            tracker, lapCount, currentLapMs, lastLapMs, bestLapMs, x, 0.0f, 1.0f);
    }
}

static bool near(float value, float expected)
{
    return fabsf(value - expected) < 0.001f;
}

static void expectText(float seconds, const char *text)
{
    char buffer[16];
    formatLiveDeltaSeconds(seconds, buffer, sizeof(buffer));
    assert(strcmp(buffer, text) == 0);
}

static void testFormatting()
{
    expectText(NAN, "--");
    expectText(INFINITY, "--");
    expectText(0.25f, "+0.250");
    expectText(-0.4f, "-0.400");
    expectText(0.0f, "+0.000");
}

static void testTrackerMagnitude()
{
    static GT7DeltaTracker tracker;
    tracker.reset();

    assert(isnan(tracker.delta()));
    for (int i = 0; i < 12; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 1000));
    assert(isnan(tracker.delta()));

    tracker.endLap(11500);
    tracker.beginLap();
    for (int i = 0; i < 6; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 1000 + 250));
    assert(near(tracker.delta(), 0.250f));

    tracker.beginLap();
    for (int i = 1; i <= 6; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 1000 - 400));
    assert(near(tracker.delta(), -0.400f));

    // A faster completed lap replaces the reference.
    tracker.beginLap();
    for (int i = 0; i < 12; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 800));
    tracker.endLap(9000);
    tracker.beginLap();
    for (int i = 0; i < 6; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 1000));
    assert(near(tracker.delta(), 1.000f));

    // A slower completed lap keeps the faster reference.
    tracker.beginLap();
    for (int i = 0; i < 12; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 1000 + 5000));
    tracker.endLap(20000);
    tracker.beginLap();
    for (int i = 0; i < 6; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 800));
    assert(near(tracker.delta(), 0.0f));

    // Too short a lap is not a reference.
    tracker.reset();
    for (int i = 0; i < 4; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 1000));
    tracker.endLap(5000);
    tracker.beginLap();
    for (int i = 0; i < 4; ++i)
        storePoint(tracker, i * 25.0f, static_cast<uint32_t>(i * 1000 + 1000));
    assert(isnan(tracker.delta()));
}

static void testSessionLaps()
{
    static GT7DeltaTracker tracker;
    GT7LapDeltaSession session;
    tracker.reset();
    session.reset();

    for (int i = 0; i < 12; ++i)
        feedPoint(session, tracker, 1, i * 1000, -1, -1, i * 25.0f);
    // This lap becomes the session best.
    session.onPacket(tracker, 2, 20, 11500, 11500, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 6; ++i)
        feedPoint(session, tracker, 2, i * 1000 + 250, 11500, 11500, i * 25.0f);
    assert(near(tracker.delta(), 0.250f));

    for (int i = 6; i < 12; ++i)
        feedPoint(session, tracker, 2, i * 1000 + 250, 11500, 11500, i * 25.0f);
    // Slower lap: bestLaptime stays at 11500, so the reference is unchanged.
    session.onPacket(tracker, 3, 20, 12000, 11500, 0.0f, 0.0f, 1.0f);
    for (int i = 1; i <= 6; ++i)
        feedPoint(session, tracker, 3, i * 1000 - 400, 12000, 11500, i * 25.0f);
    assert(near(tracker.delta(), -0.400f));

    // Crossing the line with a faster best promotes it. The old pace is then behind.
    for (int i = 7; i < 12; ++i)
        feedPoint(session, tracker, 3, i * 1000 - 400, 12000, 11500, i * 25.0f);
    session.onPacket(tracker, 4, 20, 10000, 10000, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 6; ++i)
        feedPoint(session, tracker, 4, i * 1000, 10000, 10000, i * 25.0f);
    assert(tracker.delta() > 0.0f);

    // A lap that does not beat the existing best never becomes the reference.
    tracker.reset();
    session.reset();
    for (int i = 0; i < 12; ++i)
        feedPoint(session, tracker, 1, i * 1000, -1, 90000, i * 25.0f);
    session.onPacket(tracker, 2, 20, 11500, 90000, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 6; ++i)
        feedPoint(session, tracker, 2, i * 1000 + 250, 11500, 90000, i * 25.0f);
    assert(isnan(tracker.delta()));

    // A lap joined away from the start line must not become the reference.
    tracker.reset();
    session.reset();
    for (int i = 0; i < 12; ++i)
        feedPoint(session, tracker, 1, 20000 + i * 1000, -1, -1, i * 25.0f);
    session.onPacket(tracker, 2, 20, 30000, 30000, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 6; ++i)
        feedPoint(session, tracker, 2, i * 1000 + 250, 30000, 30000, i * 25.0f);
    assert(isnan(tracker.delta()));

    // Skipping a lap count discards the mixed buffer.
    tracker.reset();
    session.reset();
    for (int i = 0; i < 12; ++i)
        feedPoint(session, tracker, 1, i * 1000, -1, -1, i * 25.0f);
    session.onPacket(tracker, 3, 20, 11500, 11500, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 6; ++i)
        feedPoint(session, tracker, 3, i * 1000 + 250, 11500, 11500, i * 25.0f);
    assert(isnan(tracker.delta()));

    // A new session clears the stored best.
    tracker.reset();
    session.reset();
    for (int i = 0; i < 12; ++i)
        feedPoint(session, tracker, 1, i * 1000, -1, -1, i * 25.0f);
    session.onPacket(tracker, 2, 20, 11500, 11500, 0.0f, 0.0f, 1.0f);
    feedPoint(session, tracker, 2, 250, 11500, 11500, 0.0f);
    assert(near(tracker.delta(), 0.250f));
    session.onPacket(tracker, 0, 0, -1, -1, 0.0f, 0.0f, 1.0f);
    assert(isnan(tracker.delta()));

    session.onPacket(tracker, 1, 0, -1, -1, NAN, 0.0f, 1.0f);
    assert(isnan(tracker.delta()));
}

int main()
{
    testFormatting();
    testTrackerMagnitude();
    testSessionLaps();
    return 0;
}
