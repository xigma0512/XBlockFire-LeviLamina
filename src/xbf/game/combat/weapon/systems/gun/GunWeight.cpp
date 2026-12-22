#include "xbf/game/combat/weapon/systems/gun/GunWeight.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::GunWeight {

namespace {
Subs gSubs;

void apply(Player& player, int slot) {
    float weight = defaultMovementSpeed(player);

    auto const& item = getSlot(player, slot);
    if (!isEmpty(item)) {
        if (KnifeSystem::isKnife(item)) {
            weight = (float)WeaponSettings::get().knife.moveSpeed;
        } else if (auto actor = ActorManager::getActor(item)) {
            weight = (float)actor->config.weight;
        }
    }
    setMovementSpeed(player, weight * (float)WeaponSettings::get().moveSpeedScale);
}
} // namespace

void init() {
    gSubs.add(events::hotbarSlotChange(), [](Player& player, int, int newSlot) { apply(player, newSlot); });
    hotbarWeaponHooks().onHotbarSent = [](Player& player) { apply(player, selectedSlot(player)); };
}

void shutdown() {
    gSubs.clear();
    hotbarWeaponHooks().onHotbarSent = nullptr;
}

} // namespace xbf::game::GunWeight
