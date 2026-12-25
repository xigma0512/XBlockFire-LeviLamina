#pragma once

namespace xbf::game::OverheadTags {

// Above the heads of the living, always there and also behind walls: a health bar, and an icon on who carries the C4.
// The players of the match, also the dead, see it on their teammates (but not on the one through
// whose eyes they look), spectators on both teams. Nobody gets it for an enemy.
// Drawn by the resource pack (overhead tags in tools/rp/gen_rp.py) from query.variant, sent only to who may see it.
void init();
void shutdown();

} // namespace xbf::game::OverheadTags
