#include "xbf/game/core/c4/states/Dropped.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"

#include <cmath>

namespace xbf::game {

namespace {
constexpr const char* DROPPED_C4_ENTITY_ID = "xblockfire:dropped_c4";
constexpr const char* C4_ITEM_ID           = "xblockfire:c4";
} // namespace

void C4DroppedState::on_entry() {
    // Always the overworld, regardless of where the C4 item was dropped.
    Actor* entity = spawnEntity(0, DROPPED_C4_ENTITY_ID, mLocation);
    if (entity) mEntity = actorIdOf(*entity);
    else xbf::logger().error("C4: failed to spawn {}", DROPPED_C4_ENTITY_ID);

    mAttackSub = events::playerAttack().subscribe([this](Player& player, Actor& hit) {
        if (!mEntity || actorIdOf(hit) != *mEntity) return;
        attemptToPickup(player);
    });

    std::string text = cat(FC::MaterialCopper, L::translate("c4.dropped"));
    HudDriver::chat(text, MemberManager::getPlayers(PlayerOptions{.team = TeamEnum::Attacker}));
}

void C4DroppedState::on_running() {
    Actor* entity = mEntity ? findActor(*mEntity) : nullptr;
    if (!entity || !isValid(entity)) {
        C4Manager::updateState(std::make_unique<C4IdleState>());
        return;
    }
    // The spin is a client animation (resource pack animation.c4.dropped_spin): server-side yaw changes stopped
    // reaching clients once the entity came to rest, so the C4 spun for about a second and then froze.
}

void C4DroppedState::on_exit() {
    if (mAttackSub) events::playerAttack().unsubscribe(mAttackSub);
    mAttackSub = 0;

    if (mEntity) {
        if (auto* entity = findActor(*mEntity)) {
            if (isValid(entity)) removeEntity(*entity);
        }
    }
}

void C4DroppedState::attemptToPickup(Player& player) {
    auto playerTeam = MemberManager::getPlayerTeam(player);
    if (playerTeam != TeamEnum::Attacker) return;

    setSlot(player, 3, makeItem(C4_ITEM_ID));

    auto attackers = MemberManager::getPlayers(PlayerOptions{.team = TeamEnum::Attacker});

    std::string text = cat(FC::Blue, L::translate("c4.pickup.broadcast", nameOf(player)));
    HudDriver::chat(text, attackers);

    C4Manager::updateState(std::make_unique<C4IdleState>());
}

} // namespace xbf::game
