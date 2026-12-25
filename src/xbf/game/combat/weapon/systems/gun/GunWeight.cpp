#include "xbf/game/combat/weapon/systems/gun/GunWeight.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::GunWeight {

namespace {
Subs gSubs;

constexpr float kUnarmed = 0.13f; // "minecraft:movement" in the behavior pack's player.json
} // namespace

void init() {
    // Every tick instead of on each slot change: whatever else changes the speed or the item is put right at once.
    gSubs.add(events::tick(), [] {
        for (auto* player : allPlayers()) update(*player);
    });
}

void shutdown() { gSubs.clear(); }

void update(Player& player) {
    float weight = kUnarmed;

    auto const& item = getSlot(player, selectedSlot(player));
    if (!isEmpty(item)) {
        if (KnifeSystem::isKnife(item)) {
            weight = (float)WeaponSettings::get().knife.moveSpeed;
        } else if (auto actor = ActorManager::getActor(item)) {
            weight = (float)actor->config.weight;
        }
    }
    setMovementSpeed(player, weight * (float)WeaponSettings::get().moveSpeedScale);
}

} // namespace xbf::game::GunWeight
