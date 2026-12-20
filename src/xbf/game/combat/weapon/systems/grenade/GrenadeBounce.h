#pragma once

#include "xbf/api/Raycast.h"
#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game {

// systems/grenade/GrenadeBounce.ts
enum class GrenadeBounceFace { Down, Up, West, East, North, South };

Vec3 getGrenadeTeleportOffset(GrenadeBounceFace face);
Vec3 calculateGrenadeReboundVector(Vec3 const& hitVector, GrenadeBounceFace face, double bounceFactor, int bounceCount);

namespace GrenadeBounce {
// Installs the projectileHitBlock handler.
void init();
void shutdown();
// Forgets the bounce counter of a grenade.
void forget(ActorId entityId);
} // namespace GrenadeBounce

} // namespace xbf::game
