#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <unordered_map>

namespace xbf::game::ShotSpread {

namespace {
// Without a jump, i.e. from a step or a ledge: in the air after this many ticks.
constexpr int STEP_DOWN_TICKS = 3;
// A jump the level has not begun after this many ticks does not take place, e.g. under a low ceiling.
constexpr int JUMP_BEGINS_TICKS = 5;

struct Air {
    int  ticks      = 0;     // without the ground
    bool jumped     = false; // the client said so, and the player has not landed since
    int  jumpWaited = 0;     // ticks on the ground since then
};

Subs                              gSubs;
std::unordered_map<PlayerId, Air> gAir;

void onTick() {
    for (auto* player : allPlayers()) {
        auto& air = gAir[idOf(*player)];
        if (!isOnGround(*player)) {
            ++air.ticks;
            continue;
        }
        if (air.ticks > 0 || ++air.jumpWaited >= JUMP_BEGINS_TICKS) air.jumped = false;
        air.ticks = 0;
    }
}

bool isInAir(Player const& player) {
    auto it = gAir.find(idOf(player));
    return it != gAir.end() && (it->second.jumped || it->second.ticks >= STEP_DOWN_TICKS);
}

double byStance(Player& player, GunActor const& gun) {
    auto const& offset = gun.config.offset;
    if (isSneaking(player)) return offset.scope;
    return prop::nativeBool(player, prop::kIsMoving).value_or(false) ? offset.hipfire + offset.movement : offset.hipfire;
}
} // namespace

void init() {
    gSubs.add(events::tick(), onTick);
    gSubs.add(events::playerJump(), [](Player& player) { gAir[idOf(player)] = Air{.jumped = true}; });
    gSubs.add(events::playerLeave(), [](Player& player) { gAir.erase(idOf(player)); });
}

void shutdown() {
    gSubs.clear();
    gAir.clear();
}

Spread widest(GunConfigType const& gun, bool sneaking) {
    auto const& fan = gun.sprayFan;
    if (!fan) return {sneaking ? gun.offset.scope : gun.offset.hipfire};
    if (sneaking) return {fan->randomSneaking, fan->most * fan->sneaking};
    return {fan->random, fan->most};
}

Spread of(Player& shooter, GunActor const& gun, double heat) {
    auto const& fan = gun.config.sprayFan;
    if (!fan) return {byStance(shooter, gun)};
    auto   open    = widest(gun.config, isSneaking(shooter));
    double radians = open.radians * heat;
    return {isInAir(shooter) ? std::max(fan->inAir, radians) : radians, open.fan * heat};
}

} // namespace xbf::game::ShotSpread
