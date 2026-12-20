#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

#include <memory>

namespace xbf::game {

// systems/gun/GunFireSystem.ts
namespace GunFireSystem {

// Subscribes itemUse / itemReleaseUse / itemStopUse / playerLeave.
void init();
void shutdown();

void startFiring(Player& player, std::shared_ptr<ItemActor> const& gunActor);
bool fireFromRelease(Player& player, std::shared_ptr<ItemActor> const& actor);
void emitGunFiredFromRelease(Player& player, FireModeEnum fireMode, int fireRate);

} // namespace GunFireSystem

} // namespace xbf::game
