#include "xbf/game/ui/hotbar/Hotbar.h"

#include "xbf/game/util/ItemStackFactory.h"

namespace xbf::game {

HotbarWeaponHooks& hotbarWeaponHooks() {
    static HotbarWeaponHooks hooks;
    return hooks;
}

namespace HotbarManager {

IHotbar getPlayerHotbar(Player& player) {
    IHotbar hotbar;
    hotbar.items = xbf::getHotbar(player);
    return hotbar;
}

void sendHotbar(Player& player, IHotbar const& hotbar) {
    auto items = hotbar.items;
    if (auto const& prepare = hotbarWeaponHooks().prepareItem)
        for (auto& item : items)
            if (!isEmpty(item)) prepare(item);
    xbf::sendHotbar(player, items);
    if (auto const& sent = hotbarWeaponHooks().onHotbarSent) sent(player);
}

IHotbar& resetItems(IHotbar& hotbar) {
    for (int index = 0; index < kHotbarSize; ++index) {
        auto const& item = hotbar.items[index];
        if (isEmpty(item)) continue;

        if (auto const& hook = hotbarWeaponHooks().resetActorItem) {
            if (auto actorItem = hook(item)) {
                hotbar.items[index] = std::move(*actorItem);
                continue;
            }
        }

        ItemStackInfo info;
        info.type        = typeOf(item);
        info.amount      = amountOf(item);
        info.nameTag     = nameTagOf(item);
        info.lore        = loreOf(item);
        info.keepOnDeath = keepOnDeathOf(item);
        info.lockMode    = lockModeOf(item);
        hotbar.items[index] = ItemStackFactory::create(info);
    }
    return hotbar;
}

} // namespace HotbarManager

namespace HotbarTemplate {

IHotbar initSpawn() {
    IHotbar hotbar;

    if (auto const& make = hotbarWeaponHooks().createSpawnSidearm) hotbar.items[1] = make();
    hotbar.items[2] = ItemStackFactory::create(ItemStackInfo{.type = "xblockfire:knife", .lockMode = ItemLockMode::LockInSlot});

    return hotbar;
}

} // namespace HotbarTemplate

} // namespace xbf::game
