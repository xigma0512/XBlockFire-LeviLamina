#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::prop {

std::optional<bool> isAlive(Player const& player) { return aliveFlag(idOf(player)); }

void setAlive(Player const& player, bool alive) { setAliveFlag(idOf(player), alive); }

std::optional<std::string> itemUuid(ItemStack const& item) { return getItemData(item, kItemUuid); }

void setItemUuid(ItemStack& item, std::string const& uuid) { setItemData(item, kItemUuid, uuid); }

} // namespace xbf::game::prop
