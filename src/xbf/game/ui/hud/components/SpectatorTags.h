#pragma once

namespace xbf::game::SpectatorTags {

// Above the head of every living player, for spectators only: a health bar, and an icon on who carries the C4.
// The players of the match, also the dead, never get any of it.
void init();
void shutdown();

} // namespace xbf::game::SpectatorTags
