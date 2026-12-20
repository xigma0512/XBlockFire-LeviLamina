#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

namespace xbf::game {

// systems/gun/GunAnimations.ts
namespace GunAnimations {
void playGunFireAnimation(Player& owner, ItemActor const& gunActor);
void playGunReloadAnimation(Player& owner, ItemActor const& gunActor);
void playGunRaiseAnimation(Player& owner, ItemActor const& gunActor);
} // namespace GunAnimations

} // namespace xbf::game
