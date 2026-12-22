#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

#include "mc/deps/core/math/Vec3.h"

#include <memory>

namespace xbf::game {

// systems/bullet/BulletSystem.ts
namespace BulletSystem {

// A shot, as it was when the trigger was pulled.
struct Shot {
    Vec3   eye;
    double offset;       // spread
    Vec3   view;         // where the player aimed
    double waitedMs = 0; // since the trigger
};

// The eye and the spread of a shot fired now.
[[nodiscard]] Shot prepare(Player& owner, ItemActor const& gunActor);

void shoot(Player& owner, std::shared_ptr<ItemActor> const& gunActor, Shot const& shot);

} // namespace BulletSystem

} // namespace xbf::game
