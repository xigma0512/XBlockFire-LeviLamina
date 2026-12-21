#pragma once

namespace xbf::game::Performance {

// Rolling 20-tick averages. tps: from the time between ticks; mspt: how long the level tick itself took.
void   init();
void   shutdown();
double tps();
double mspt();

} // namespace xbf::game::Performance
