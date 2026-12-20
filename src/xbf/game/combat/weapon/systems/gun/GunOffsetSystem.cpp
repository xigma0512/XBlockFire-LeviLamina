#include "xbf/game/combat/weapon/systems/gun/GunOffsetSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/weapon/components/gun/GunOffsetComponent.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

double getPlayerGunOffset(Player& player, ItemActor const& gunActor) {
    auto* offsetComp = gunActor.getComponent<GunOffsetComponent>();
    if (!offsetComp) return 0;

    bool isMoving = prop::nativeBool(player, prop::kIsMoving).value_or(false);
    if (isSneaking(player)) return offsetComp->scope;
    if (isMoving) return offsetComp->hipfire + offsetComp->movement;
    return offsetComp->hipfire;
}

} // namespace xbf::game
