#pragma once

#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/combat/weapon/systems/gun/ViewKick.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

class Player;

// For the test servers of the prototype "slower while firing": data/firing/<start>.jsonl, one line per event, players only as
// p1, p2, ... like in the match records.
//  shot  every shot of a real player. `held`: the trigger was down already, so the first shot of a press has false. The
//        distance and the speed of the target are those of who was hit, or of the enemy next to the crosshair.
//        `climb`: of the spray, in degrees; with the mode "climb" the bullet flew that much above `pitch`, where the client
//        was looking. `sent`: with the mode "view", the pitch the client was told. Pitches are those of the game: down is positive.
//  return  a step of the way back in the mode "view", `sent` as above.
//  view    every input during a view kick and a second after it: the pitch the client reports, `moved`: how much of the change
//        since the last one is the player's (up is positive), `arrived`: packets it shows for the first time, `lost`: packets
//        that never showed, `left`: degrees still to be given back.
//  walk  the speed over two seconds of walking straight on, with and without the trigger held. `share`: of the last speed
//        without it, with the same gun.
namespace xbf::game::FiringLog {

void init();
void shutdown();

struct Fired {
    std::string        gun;
    ShotSpread::Spread spread;
    bool               ruled; // the gun has a TriggerSpread: accurate or wide says something
    int                shotOfSpray;
    std::optional<double> climb; // degrees; nullopt: the gun does not climb now
    bool               held;
    Vec3               feet, eye;
    std::optional<double> sentPitch{}; // the view kick
};

// `view`: where the shooter aimed. `hit`: the enemy the bullet, or one of its pellets, has hit.
void shot(Player& shooter, Fired const& fired, Vec3 const& view, std::optional<BulletSystem::BulletHit> const& hit);

void view(Player& player, double pitch, ViewKick::Ledger::Report const& report, double left);
void viewReturns(Player& player, double sentPitch);

} // namespace xbf::game::FiringLog
