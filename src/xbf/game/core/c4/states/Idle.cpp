#include "xbf/game/core/Room.h"
#include "xbf/game/core/c4/states/Idle.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/HoldToUse.h"
#include "xbf/game/core/c4/states/Dropped.h"
#include "xbf/game/core/c4/states/Planting.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

namespace xbf::game {

namespace {

// Why the C4 cannot be planted by this player here; nullptr when it can.
char const* refusal(Player& player) {
    if (!MemberManager::isFighting(player) || MemberManager::getPlayerTeam(player) != TeamEnum::Attacker) return "c4.planting.not_attacker";
    return isOverBombSite(player) ? nullptr : "c4.planting.outside_range";
}

} // namespace

void C4IdleState::on_entry() {
    // Overworld only: every dropped_c4 / planted_c4 entity (BP family "c4").
    for (auto const* type : {EntityIds::DroppedC4, EntityIds::PlantedC4}) {
        for (auto* c4 : actorsOfType(0, type)) removeEntity(*c4);
    }

    // Only the message: the use itself is never cancelled (HoldToUse.h).
    mItemUseSub = events::itemUse().subscribe([](events::ItemUse& ev) {
        if (typeOf(ev.item) != ItemIds::C4 || prop::isShownItem(ev.item) || !MemberManager::includePlayer(ev.player)) return;
        if (auto const* reason = refusal(ev.player))
            gameEvents::playerHint().emit({ev.player, cat(FC::Red, L::translate(reason)), 40});
    });

    mActorSpawnSub = events::actorSpawn().subscribe([](Actor& entity) {
        if (!isValid(&entity)) return;

        auto const* item = droppedItemOf(entity);
        if (!item || typeOf(*item) != ItemIds::C4) return;

        Vec3    loc     = location(entity);
        Player* thrower = nullptr; // the nearest: it has just left their hand
        for (auto* player : gameroom().players({.team = TeamEnum::Attacker})) {
            if (!MemberManager::isFighting(*player) || dimensionOf(*player) != dimensionOf(entity)) continue;
            if (!thrower || xbf::math::distance(headLocation(*player), loc) < xbf::math::distance(headLocation(*thrower), loc))
                thrower = player;
        }
        if (!thrower || xbf::math::distance(headLocation(*thrower), loc) > 2) {
            removeEntity(entity);
            xbf::logger().error("C4 item at {{{}, {}, {}}}, but nobody who could have thrown it", loc.x, loc.y, loc.z);
            return;
        }

        C4Manager::updateState(C4DroppedState::thrownBy(*thrower));
        if (isValid(&entity)) removeEntity(entity);
    });
}

void C4IdleState::on_running() {
    if (!C4PlantingState::isPhaseForPlanting()) return;
    for (auto* player : gameroom().players({.team = TeamEnum::Attacker})) {
        if (!HoldToUse::isHolding(*player, ItemIds::C4) || !ItemRaise::isRaised(*player) || refusal(*player)) continue;
        C4Manager::updateState(std::make_unique<C4PlantingState>(idOf(*player)));
        return;
    }
}

void C4IdleState::on_exit() {
    if (mItemUseSub) events::itemUse().unsubscribe(mItemUseSub);
    if (mActorSpawnSub) events::actorSpawn().unsubscribe(mActorSpawnSub);
    mItemUseSub = mActorSpawnSub = 0;
}

} // namespace xbf::game
