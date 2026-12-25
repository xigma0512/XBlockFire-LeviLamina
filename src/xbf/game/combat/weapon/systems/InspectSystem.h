#pragma once

namespace xbf::game::InspectSystem {

// Left click with a gun or the knife in hand: the owner's client shows it from both sides (player:inspect_seq, first person
// only, tools/rp/gen_gun_anim.py). Nothing waits for it, and whatever the weapon does ends it on the client.
void init();
void shutdown();

} // namespace xbf::game::InspectSystem
