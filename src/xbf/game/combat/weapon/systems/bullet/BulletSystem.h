#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

#include <memory>

namespace xbf::game {

// systems/bullet/BulletSystem.ts
namespace BulletSystem {

void shoot(Player& owner, std::shared_ptr<ItemActor> const& gunActor);

} // namespace BulletSystem

} // namespace xbf::game
