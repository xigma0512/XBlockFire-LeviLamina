#include "xbf/game/util/Entity.h"

#include "xbf/api/Items.h"

namespace xbf::game {

ItemStack const* getPlayerHandItem(Player& player) {
    auto const& item = mainhandItem(player);
    return isEmpty(item) ? nullptr : &item;
}

} // namespace xbf::game
