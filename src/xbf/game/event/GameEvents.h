#pragma once

#include "xbf/api/Server.h"
#include "xbf/api/Signal.h"
#include "xbf/game/combat/weapon/WeaponEnum.h"

#include <optional>
#include <string>

namespace xbf::game {

// event/GameEvent.ts payloads. Players/entities are referenced by id (resolve with xbf::findPlayer /
// xbf::findActor at handling time; either may no longer exist).
struct PlayerDiedEvent {
    PlayerId                deadPlayer;
    std::optional<ActorId>  attacker; // any entity (player, projectile owner, grenade...). Consumers keep Players only.
    bool                    headshot = false; // the last hit was a bullet to the head
    std::string             weapon;           // shop product id, "knife" or "c4" (no attacker); empty when unknown
};

struct GunFiredEvent {
    PlayerId     shooter;
    FireModeEnum fireMode;
    double       fireRate; // ms
};

// event/EventEmitter.ts `gameEvents`: typed synchronous bus built on xbf::Signal.
//   auto id = gameEvents::playerDied().subscribe([](PlayerDiedEvent const& ev) { ... });
//   gameEvents::playerDied().emit(PlayerDiedEvent{...});
namespace gameEvents {
Signal<PlayerDiedEvent const&>& playerDied();
Signal<GunFiredEvent const&>&   gunFired();
} // namespace gameEvents

} // namespace xbf::game
