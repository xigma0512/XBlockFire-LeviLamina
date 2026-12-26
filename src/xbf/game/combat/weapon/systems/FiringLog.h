#pragma once

#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

class Player;

// For the test servers of the prototype "slower while firing": data/firing/<start>.jsonl, one line per event, players only as
// p1, p2, ... like in the match records.
//  shot  every shot of a real player. `held`: the trigger was down already, so the first shot of a press has false. The
//        distance and the speed of the target are those of who was hit, or of the enemy next to the crosshair.
//        `fan`: how far this one could go astray, in degrees, on top of `random` (radians).
//  walk  the speed over two seconds of walking straight on, with and without the trigger held. `share`: of the last speed
//        without it, with the same gun.
namespace xbf::game::FiringLog {

void init();
void shutdown();

struct Fired {
    std::string        gun;
    ShotSpread::Spread spread;
    bool               ruled; // the gun has a TriggerSpread: accurate or wide says something
    GunActor::SprayShot shot;
    bool               held;
    Vec3               feet, eye;
};

// `view`: where the shooter aimed. `hit`: the enemy the bullet, or one of its pellets, has hit.
void shot(Player& shooter, Fired const& fired, Vec3 const& view, std::optional<BulletSystem::BulletHit> const& hit);

} // namespace xbf::game::FiringLog
