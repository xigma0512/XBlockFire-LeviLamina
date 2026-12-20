#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

namespace xbf::game {

// systems/gun/GunAnimations.ts
namespace GunAnimations {
// firstOfPress: the shot fired directly by a trigger press / release (not a later full-auto shot). Only that shot is
// predicted on the shooter's client (FirePrediction), so only then is the shooter's own sound left out.
void playGunFireAnimation(Player& owner, ItemActor const& gunActor, bool firstOfPress = false);
void playGunReloadAnimation(Player& owner, ItemActor const& gunActor);
void playGunRaiseAnimation(Player& owner, ItemActor const& gunActor);
} // namespace GunAnimations

} // namespace xbf::game
