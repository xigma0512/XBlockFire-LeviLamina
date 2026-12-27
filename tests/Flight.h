#pragma once

#include "fake/FakeApi.h"

#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"

namespace check {

// What the engine does with a grenade in a tick. False: it lies there from now on.
inline bool moveGrenade(fake::Actor& grenade) {
    using namespace xbf;
    if (auto hit = getBlockFromRay(0, grenade.pos, grenade.velocity, (float)math::length(grenade.velocity))) {
        if (!fake::hitBlock(grenade, *hit)) {
            if (hit->face == BlockFace::Up) grenade.pos = hit->hitPos;
            return false;
        }
    }
    grenade.pos = math::add(grenade.pos, grenade.velocity);
    grenade.velocity.y -= (float)game::GrenadeFlight::GRAVITY;
    return true;
}

} // namespace check
