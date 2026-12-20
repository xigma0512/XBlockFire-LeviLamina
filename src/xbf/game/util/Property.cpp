#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::prop {

std::optional<bool> isAlive(Player const& player) {
    auto v = getDynamic(idOf(player), kIsAlive);
    if (!v) return std::nullopt;
    if (auto* b = std::get_if<bool>(&*v)) return *b;
    return std::nullopt;
}

void setAlive(Player const& player, bool alive) { setDynamic(idOf(player), kIsAlive, DynamicValue{alive}); }

bool isHoldingGun(Player const& player) { return getDynamicBool(idOf(player), kIsHoldingGun, false); }

std::optional<std::string> itemUuid(ItemStack const& item) { return getItemData(item, kItemUuid); }

void setItemUuid(ItemStack& item, std::string const& uuid) { setItemData(item, kItemUuid, uuid); }

} // namespace xbf::game::prop
