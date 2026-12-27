#pragma once

#include "xbf/api/HitchLog.h"

#include <functional>
#include <vector>

namespace xbf::Performance {

// Rolling 20-tick averages. tps: from the time between ticks; mspt: how long the level tick itself took.
// From init() on every hitch is written to the log; `scene` says what goes on at that moment.
void   init(std::function<Hitch::Scene()> scene);
void   shutdown();
double tps();
double mspt();

// The hitches of the last 20 seconds, the oldest first, with `at` as milliseconds ago.
std::vector<Hitch> recentHitches();

// Internal (Events.cpp): around every pass of the server's main loop, on the server thread.
void beginPass();
void endPass();

} // namespace xbf::Performance
