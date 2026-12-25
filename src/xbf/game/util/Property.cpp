#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::prop {

std::optional<bool> isAlive(Player const& player) { return aliveFlag(idOf(player)); }

void setAlive(Player const& player, bool alive) { setAliveFlag(idOf(player), alive); }

std::optional<std::string> itemUuid(ItemStack const& item) { return getItemData(item, kItemUuid); }

void setItemUuid(ItemStack& item, std::string const& uuid) { setItemData(item, kItemUuid, uuid); }

namespace {
constexpr const char* kShownItem = "xblockfire:shown";
}
bool isShownItem(ItemStack const& item) { return getItemData(item, kShownItem).has_value(); }
void markShownItem(ItemStack& item) { setItemData(item, kShownItem, "1"); }

} // namespace xbf::game::prop
