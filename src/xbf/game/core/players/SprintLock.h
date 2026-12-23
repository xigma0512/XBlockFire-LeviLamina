#pragma once

namespace xbf::game::SprintLock {

// No sprinting during a match. The client decides by itself whether it may sprint, from its food bar: 6 or less and it
// cannot. So the bar is held at exactly 6 (low enough for that and for no natural healing, high enough not to starve)
// and filled up again in the lobby.
void init();
void shutdown();

} // namespace xbf::game::SprintLock
