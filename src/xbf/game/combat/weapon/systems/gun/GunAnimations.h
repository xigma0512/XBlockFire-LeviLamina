#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/GunActor.h"

namespace xbf::game {

namespace GunAnimations {
// firstOfPress: the shot fired directly by a trigger press / release (not a later full-auto shot). Only that shot is
// predicted on the shooter's client (FirePrediction), so only then is the shooter's own sound left out.
// wide: the shooter is to notice it. They hear it lower, and only then a gun with a TriggerSpread shakes the camera.
// heat: of the shot. With an opening SprayFan the camera shakes from the second shot on, the harder the wider it is, and
// nothing sounds lower.
void playGunFireAnimation(Player& owner, GunActor const& gunActor, bool firstOfPress, bool wide, double heat);
void playGunReloadAnimation(Player& owner, GunActor const& gunActor);
// The bolt or pump being worked after a shot (GunConfigs: workedByHand), to be played BOLT_DELAY_MS after it (the animation is part of the
// fire animation in tools/rp/gen_gun_anim.py).
constexpr int BOLT_DELAY_MS = 400;
void          playGunBoltAnimation(Player& owner, GunActor const& gunActor);
void playGunRaiseAnimation(Player& owner, GunActor const& gunActor);
} // namespace GunAnimations

} // namespace xbf::game
