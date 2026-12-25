#include "xbf/game/player/LobbyInventory.h"

#include "xbf/api/Items.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lang.h"

namespace xbf::game {

void setupLobbyPlayer(Player& player) {
    clearInventory(player);

    auto menuItem = makeItem(ItemSpec{
        .type     = ItemIds::LobbyMenu,
        .nameTag  = L::translate("menu.title"),
        .lockMode = ItemLockMode::LockInSlot, // cannot be moved or dropped
    });
    setSlot(player, LOBBY_MENU_SLOT, menuItem);
}

} // namespace xbf::game
