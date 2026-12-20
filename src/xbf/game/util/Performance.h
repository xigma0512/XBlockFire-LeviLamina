#pragma once

namespace xbf::game::Performance {

// utils/others/Performance.ts: rolling 20-tick average, sampled every tick.
void   init();
void   shutdown();
double tps();
double mspt();

} // namespace xbf::game::Performance
