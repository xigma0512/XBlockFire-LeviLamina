#pragma once

namespace xbf::game::SpectatorTags {

// Above the head of every living player, for spectators only: a health bar, and an icon on who carries the C4.
// Always there, also behind walls. The players of the match, also the dead, never get any of it.
// Drawn by the resource pack (spectator tags in tools/rp/gen_rp.py) from query.variant, which only the spectators' clients get.
void init();
void shutdown();

} // namespace xbf::game::SpectatorTags
