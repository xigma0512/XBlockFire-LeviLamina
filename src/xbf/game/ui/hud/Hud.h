#pragma once

namespace xbf::game::Hud {

// Shows on the screen what the game events report.
//
// init() must run before everything that uses the scheduler every tick, and shutdown() after everything that emits events:
// HudDriver sends once per tick and must do so before that tick's messages are pushed (their durations count on it), and
// Combat::shutdown() still takes the scope off the screen.
void init();
void shutdown();

} // namespace xbf::game::Hud
