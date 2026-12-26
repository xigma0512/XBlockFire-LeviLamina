#include "xbf/game/core/drops/TouchPickup.h"

#include "xbf/api/Actors.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/phys/AABB.h"

namespace xbf::game::TouchPickup {

bool isAble(Player& player) { return !isSimulated(player) && MemberManager::isFighting(player) && hasLivingBody(player); }

bool touches(Player& player, Actor& thing) {
    if (dimensionOf(player) != dimensionOf(thing)) return false;
    AABB const a = hitbox(player), b = hitbox(thing);
    return a.min.x < b.max.x && b.min.x < a.max.x && a.min.y < b.max.y && b.min.y < a.max.y && a.min.z < b.max.z && b.min.z < a.max.z;
}

} // namespace xbf::game::TouchPickup
