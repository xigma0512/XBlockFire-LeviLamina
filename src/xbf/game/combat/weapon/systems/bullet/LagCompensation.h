#pragma once

#include "xbf/api/Server.h"

#include "mc/world/phys/AABB.h"

// Shooters aim at where they see the others, which is where those were a moment ago: the position needs half a round trip
// to reach the client, the client smooths it, and the shot needs the other half to come back. Bullets are therefore tested
// against the hitboxes of that moment. Nobody is moved, only the test looks at older boxes.
namespace xbf::game::LagCompensation {

constexpr int HISTORY_MS = 600; // how far back boxAt() knows the hitboxes

void init();
void shutdown();

// How old the picture is that `shooter` sees right now, limited by the settings; 0 when switched off.
[[nodiscard]] double rewindMs(Player const& shooter);

// The hitbox `player` had `msAgo`, but not from before a teleport.
[[nodiscard]] AABB boxAt(Player const& player, double msAgo);

} // namespace xbf::game::LagCompensation
