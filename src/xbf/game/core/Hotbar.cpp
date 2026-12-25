#include "xbf/game/core/Hotbar.h"

#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunWeight.h"
#include "xbf/game/core/shop/ShopTypes.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Property.h"

#include <utility>

namespace xbf::game {

namespace HotbarManager {

IHotbar getPlayerHotbar(Player& player) {
    IHotbar hotbar;
    hotbar.items = xbf::getHotbar(player);
    for (auto& item : hotbar.items)
        if (typeOf(item) == ItemIds::C4 && !prop::isShownItem(item)) {
            std::swap(item, hotbar.items[C4_SLOT]);
            break;
        }
    return hotbar;
}

void sendHotbar(Player& player, IHotbar const& hotbar) {
    auto items = hotbar.items;
    for (auto& item : items) {
        if (!isEmpty(item) && ActorManager::getActor(item)) setLockMode(item, ItemLockMode::None);
    }
    xbf::sendHotbar(player, items);
    GunWeight::update(player); // the item in hand may be another one without a slot change
}

IHotbar& resetItems(IHotbar& hotbar) {
    for (int index = 0; index < kHotbarSize; ++index) {
        auto const& item = hotbar.items[index];
        if (isEmpty(item)) continue;

        if (auto gun = ActorManager::getActor(item)) {
            ActorManager::removeActor(gun->uuid);
            hotbar.items[index] = createGunActor(gun->config.id)->item;
            continue;
        }

        ItemSpec info;
        info.type        = typeOf(item);
        info.amount      = amountOf(item);
        info.nameTag     = nameTagOf(item);
        info.lore        = loreOf(item);
        info.keepOnDeath = keepOnDeathOf(item);
        info.lockMode    = lockModeOf(item);
        hotbar.items[index] = makeItem(info);
    }
    return hotbar;
}

} // namespace HotbarManager

namespace HotbarTemplate {

IHotbar initSpawn() {
    IHotbar hotbar;

    hotbar.items[1] = createGunActor(DEFAULT_SECONDARY)->item;
    hotbar.items[2] = makeItem(ItemSpec{.type = ItemIds::Knife, .lockMode = ItemLockMode::LockInSlot});

    return hotbar;
}

} // namespace HotbarTemplate

} // namespace xbf::game
