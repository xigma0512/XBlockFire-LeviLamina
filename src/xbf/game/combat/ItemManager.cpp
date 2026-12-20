#include "xbf/game/combat/ItemManager.h"

#include "xbf/api/Server.h"

#include "ll/api/io/Logger.h"

namespace xbf::game::UnCommonItems {

std::optional<ItemStack> getItem(Config::uncommon_items::Item type) {
    constexpr auto loc = Config::uncommon_items::CONTAINER_LOCATION;

    // overworld = dimension 0
    auto item = getContainerItem(0, loc.x, loc.y, loc.z, (int)type);
    if (!item) {
        logger().error("UnCommonItems: container item (slot {}) is unavailable.", (int)type);
        return std::nullopt;
    }
    setLockMode(*item, ItemLockMode::LockInSlot);
    return item;
}

} // namespace xbf::game::UnCommonItems
