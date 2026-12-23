#include "xbf/api/PreciseClock.h"

#include <chrono>

// winmm.dll; declared here to keep windows.h out
extern "C" __declspec(dllimport) unsigned __stdcall timeBeginPeriod(unsigned ms);
extern "C" __declspec(dllimport) unsigned __stdcall timeEndPeriod(unsigned ms);
// kernel32.dll (processthreadsapi.h)
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess();
extern "C" __declspec(dllimport) int __stdcall SetProcessInformation(void* process, int infoClass, void* info, unsigned long size);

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

// Windows 11 ignores timeBeginPeriod while the window of the process is minimized or fully covered, which is what happens
// to the server's console as soon as somebody plays full screen on the same computer. This opts out of it.
void keepTimerResolution(bool keep) {
    struct {
        unsigned long version = 1, controlMask = 0, stateMask = 0;
    } state;                                        // PROCESS_POWER_THROTTLING_STATE
    constexpr int           kPowerThrottling = 4;   // ProcessPowerThrottling
    constexpr unsigned long kIgnoreTimer     = 0x4; // PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION
    if (keep) state.controlMask = kIgnoreTimer;     // controlled by us, and off
    SetProcessInformation(GetCurrentProcess(), kPowerThrottling, &state, sizeof(state)); // fails harmlessly on Windows 10
}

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
    keepTimerResolution(fine);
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

double steadyMs() { return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count(); }

double rate() { return gRate; }

} // namespace xbf::preciseClock
