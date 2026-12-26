#include "xbf/game/core/c4/states/Dropped.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/weapon/systems/InspectSystem.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/drops/DropScatter.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>

namespace xbf::game {

namespace {

constexpr float CLEAR = 0.5f; // blocks between the thrower and the C4

// No margin: whatever is between the two, a wall or a floor, keeps the boxes apart.
bool overlap(AABB const& a, AABB const& b) {
    return a.min.x < b.max.x && b.min.x < a.max.x && a.min.y < b.max.y && b.min.y < a.max.y && a.min.z < b.max.z && b.min.z < a.max.z;
}

// Seen from above: one that is thrown straight up comes down again.
bool isClear(AABB const& a, AABB const& b) {
    float x = std::max({a.min.x - b.max.x, b.min.x - a.max.x, 0.0f}), z = std::max({a.min.z - b.max.z, b.min.z - a.max.z, 0.0f});
    return std::hypot(x, z) >= CLEAR;
}

bool mayPickUp(Player& player) {
    return MemberManager::isFighting(player) && MemberManager::getPlayerTeam(player) == TeamEnum::Attacker;
}

} // namespace

std::unique_ptr<C4DroppedState> C4DroppedState::thrownBy(Player& player) {
    constexpr float SPEED = 0.35f, UP = 0.15f; // blocks per tick: lands about two blocks ahead when looking level

    // In the middle of the player, where there is room for it also beside a wall.
    Vec3 from = location(player);
    from.y    = headLocation(player).y - 0.4f;

    auto state       = std::make_unique<C4DroppedState>(from);
    Vec3 view        = viewDirection(player);
    state->mVelocity = Vec3{view.x * SPEED, view.y * SPEED + UP, view.z * SPEED};
    state->mThrower  = idOf(player);
    return state;
}

void C4DroppedState::on_entry() {
    // Always the overworld, regardless of where the C4 item was dropped.
    Actor* entity = spawnEntity(0, EntityIds::DroppedC4, mLocation);
    if (entity) {
        mEntity = actorIdOf(*entity);
        if (mSpot) DropScatter::toss(*entity, *mSpot);
        else if (mVelocity) setVelocity(*entity, *mVelocity);
    } else xbf::logger().error("C4: failed to spawn {}", EntityIds::DroppedC4);

    mAttackSub = events::playerAttack().subscribe([this](Player& player, Actor& hit) {
        if (!mEntity || actorIdOf(hit) != *mEntity) return;
        pickUpByClick(player);
    });

    std::string text = cat(FC::MaterialCopper, L::translate("c4.dropped"));
    Chat::announce(text, MemberManager::getPlayers(PlayerOptions{.team = TeamEnum::Attacker}));
}

void C4DroppedState::on_running() {
    Actor* entity = mEntity ? findActor(*mEntity) : nullptr;
    if (!entity || !isValid(entity)) {
        C4Manager::updateState(std::make_unique<C4IdleState>());
        return;
    }
    pickUpByTouch(*entity);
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

void C4DroppedState::pickUpByClick(Player& player) {
    if (!mayPickUp(player)) return;
    setSlot(player, C4_SLOT, makeItem(ItemIds::C4));
    InspectSystem::clickUsed(player);
    pickedUp(player);
}

void C4DroppedState::pickUpByTouch(Actor& c4) {
    if (mThrower) {
        auto* thrower = findPlayer(*mThrower);
        if (!thrower || isClear(hitbox(*thrower), hitbox(c4))) mThrower.reset();
    }
    auto* player = touching(c4);
    if (!player) return;
    setSlotAlone(*player, C4_SLOT, makeItem(ItemIds::C4)); // they may be shooting
    pickedUp(*player);
}

Player* C4DroppedState::touching(Actor& c4) const {
    auto const box     = hitbox(c4);
    Player*    nearest = nullptr;
    double     least   = 0;
    for (auto* player : MemberManager::getPlayers({.team = TeamEnum::Attacker})) {
        // A bot goes and clicks on it (BotBrain): one that only stands there must not catch what a person throws to another.
        if (isSimulated(*player) || idOf(*player) == mThrower || !mayPickUp(*player) || !hasLivingBody(*player)) continue;
        if (dimensionOf(*player) != dimensionOf(c4) || !overlap(hitbox(*player), box)) continue;
        double distance = math::distance(location(*player), location(c4));
        if (nearest && distance >= least) continue;
        nearest = player;
        least   = distance;
    }
    return nearest;
}

void C4DroppedState::pickedUp(Player& player) {
    if (selectedSlot(player) == C4_SLOT) ItemRaise::itemChanged(player);

    std::string text = cat(FC::Blue, L::translate("c4.pickup.broadcast", nameOf(player)));
    Chat::announce(text, MemberManager::getPlayers(PlayerOptions{.team = TeamEnum::Attacker}));

    C4Manager::updateState(std::make_unique<C4IdleState>());
}

} // namespace xbf::game
