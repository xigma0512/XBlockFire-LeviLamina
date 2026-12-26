#pragma once

#include "xbf/game/combat/weapon/GunActor.h"

class Player;

// How far a shot may go astray. Most guns: by stance and movement. Guns with a TriggerSpread: by the trigger, and whether the
// shooter is in the air.
namespace xbf::game::ShotSpread {

enum class Reason { None, InAir, Scope, Spray };

struct Spread {
    double radians;
    Reason reason = Reason::None; // why it is wide
    double fan    = 0;            // degrees, on top: the size of the SprayFan

    [[nodiscard]] bool wide() const { return reason != Reason::None; }
};

void init();
void shutdown();

// Of a shot fired now. `scopedMs`: how long the scope has been open.
[[nodiscard]] Spread of(Player& shooter, GunActor const& gun, GunActor::SprayShot const& shot, int scopedMs = 0);

} // namespace xbf::game::ShotSpread
