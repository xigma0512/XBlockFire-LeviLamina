#include "xbf/game/player/LobbyInventory.h"

#include "xbf/api/Items.h"
#include "xbf/game/settings/Ids.h"

namespace xbf::game {

void setupLobbyPlayer(Player& player) {
    clearInventory(player);

    auto menuItem = makeItem(ItemSpec{
        .type     = ItemIds::LobbyMenu,
        .nameTag  = std::string("Game Menu"),
        .lockMode = ItemLockMode::LockInSlot, // cannot be moved or dropped
    });
    setSlot(player, LOBBY_MENU_SLOT, menuItem);
}

} // namespace xbf::game
