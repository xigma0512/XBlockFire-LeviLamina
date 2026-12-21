#pragma once

#include "xbf/api/Raycast.h"
#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game {

// systems/bullet/BulletAnimation.ts
namespace BulletAnimation {
void spawnBulletEffects(Player& shooter, Vec3 const& hitLocation, std::optional<BlockHit> const& raycast, bool tracer);
} // namespace BulletAnimation

} // namespace xbf::game
