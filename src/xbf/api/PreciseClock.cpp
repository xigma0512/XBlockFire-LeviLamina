#include "xbf/api/PreciseClock.h"

#include <chrono>

// winmm.dll; declared here to keep windows.h out
extern "C" __declspec(dllimport) unsigned __stdcall timeBeginPeriod(unsigned ms);
extern "C" __declspec(dllimport) unsigned __stdcall timeEndPeriod(unsigned ms);

namespace xbf::preciseClock {

namespace {
using Clock = std::chrono::steady_clock;

constexpr auto STEP           = std::chrono::milliseconds(STEP_MS);
constexpr int  STEPS_PER_TICK = 50 / STEP_MS;
constexpr int  MAX_CATCH_UP   = 10; // after a stall longer than 100 ms the rest is dropped, not fired in one burst

bool              gFine = false;
Clock::time_point gNext{};

// rate(): how many times per second steps were run (a round that catches up several steps counts once)
int               gRounds = 0;
double            gRate   = 0;
Clock::time_point gRateSince{};

void countRound(Clock::time_point now) {
    ++gRounds;
    auto elapsed = now - gRateSince;
    if (elapsed < std::chrono::seconds(1)) return;
    gRate      = gRounds / std::chrono::duration<double>(elapsed).count();
    gRounds    = 0;
    gRateSince = now;
}
} // namespace

Scheduler& scheduler() {
    static Scheduler instance;
    return instance;
}

void setFine(bool fine) {
    if (fine == gFine) return;
    gFine = fine;
    gNext = Clock::now();
    // Without it the main loop sleeps in steps of 15.6 ms and the steps would come in pairs.
    if (fine) timeBeginPeriod(1);
    else timeEndPeriod(1);
}

void onMainLoop() {
    if (!gFine) return;
    auto now = Clock::now();
    if (now < gNext) return;
    if (now - gNext > STEP * MAX_CATCH_UP) gNext = now - STEP * MAX_CATCH_UP;
    for (; gNext <= now; gNext += STEP) scheduler().tick();
    countRound(now);
}

void onLevelTick() {
    if (gFine) return;
    for (int i = 0; i < STEPS_PER_TICK; ++i) scheduler().tick();
    countRound(Clock::now());
}

double rate() { return gRate; }

} // namespace xbf::preciseClock
