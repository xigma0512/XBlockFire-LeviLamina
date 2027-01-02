#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/player/RoomAudience.h"

namespace xbf::game::GrenadeBounce {

namespace {
// false: vanilla behaviour, the projectile sticks in the block
bool onProjectileHitBlock(Actor& projectile, BlockHit const& hit, Vec3 const& hitVector) {
    if (!isValid(&projectile)) return false;

    auto handler = GrenadeSystem::getHandler(actorIdOf(projectile));
    if (!handler) return false; // not a grenade
    if (hit.face == BlockFace::Up && handler->onLanded(hit.hitPos)) return false;

    auto next = GrenadeFlight::rebound(dimensionOf(projectile), hit, hitVector, ++handler->bounces);
    teleport(projectile, next.position);
    if (next.rests) {
        handler->onRest();
        return false;
    }
    setVelocity(projectile, next.velocity);
    prop::setNative(projectile, prop::kGrenadeSpin, handler->bounces == 1 ? 2 : 1);
    RoomAudience::sound(handler->room, dimensionOf(projectile), handler->config().bounceSound, location(projectile), 2.0f);
    return true;
}
} // namespace

void init() { events::setProjectileHitBlockHandler(onProjectileHitBlock); }

void shutdown() { events::setProjectileHitBlockHandler(nullptr); }

} // namespace xbf::game::GrenadeBounce
