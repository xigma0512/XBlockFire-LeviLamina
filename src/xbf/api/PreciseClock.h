#pragma once

#include "xbf/api/Scheduler.h"

#include <cstdint>

// A 100 Hz clock for the weapons (fire rate, raise, reload, knife). The level itself stays at 20 ticks per second:
// vanilla physics count ticks, so a faster level tick would speed up everything else and leave the client behind.
//
// The server's main loop also runs between two level ticks (about every 5 ms with a 1 ms Windows timer). Each round
// executes the steps that are due, on the server thread, exactly like the packets handled there.
namespace xbf::preciseClock {

constexpr int STEP_MS = 10;

// Ticks once per step; its "ticks" are steps of STEP_MS.
Scheduler& scheduler();

[[nodiscard]] constexpr int steps(int ms) { return (ms + STEP_MS / 2) / STEP_MS; }
[[nodiscard]] inline std::int64_t nowMs() { return (std::int64_t)scheduler().currentTick() * STEP_MS; }

// Milliseconds of the system clock, for measuring (not in steps).
[[nodiscard]] double steadyMs();

// true: 100 Hz between the level ticks; false: every level tick runs its 5 steps at once (20 Hz precision).
void setFine(bool fine);

// Internal (Events.cpp), on the server thread.
void onMainLoop();
void onLevelTick();

// Runs per second over the last second or so, for the debug line.
[[nodiscard]] double rate();

} // namespace xbf::preciseClock
