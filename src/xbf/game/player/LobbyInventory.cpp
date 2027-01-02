#include "xbf/game/player/LobbyInventory.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include "mc/world/item/ItemStack.h"

namespace xbf::game {

namespace {
constexpr int CHECK_INTERVAL = 20; // ticks

Subs gSubs;

ItemStack menuItem(char const* type, char const* nameKey) {
    return makeItem(ItemSpec{
        .type     = type,
        .nameTag  = L::translate(nameKey),
        .lockMode = ItemLockMode::LockInSlot, // cannot be moved or dropped
    });
}

ItemStack adminMenuItem() { return menuItem(ItemIds::AdminMenu, "admin.title"); }

// There is no event for a change of the permission.
void updateAdminItems() {
    if (scheduler().currentTick() % CHECK_INTERVAL != 0) return;
    for (auto* player : allPlayers()) {
        int slot = 0;
        if (typeOf(getSlot(*player, QUICK_JOIN_SLOT)) == ItemIds::QuickJoin) slot = LOBBY_ADMIN_SLOT;
        else if (typeOf(getSlot(*player, LOBBY_MENU_SLOT)) == ItemIds::LobbyMenu) slot = ADMIN_MENU_SLOT;
        else continue; // has the equipment of a match
        bool has = typeOf(getSlot(*player, slot)) == ItemIds::AdminMenu;
        if (has != isOperator(*player)) setSlotAlone(*player, slot, has ? ItemStack{} : adminMenuItem());
    }
}
} // namespace

void setupLobbyPlayer(Player& player) {
    clearInventory(player);
    bool smallLobby = MemberManager::roomOf(player) == kLobbyRoom;
    if (smallLobby) {
        setSlot(player, QUICK_JOIN_SLOT, menuItem(ItemIds::QuickJoin, "menu.quick_join"));
        setSlot(player, ROOM_LIST_SLOT, menuItem(ItemIds::RoomList, "rooms.title"));
    } else {
        setSlot(player, LOBBY_MENU_SLOT, menuItem(ItemIds::LobbyMenu, "menu.title"));
    }
    if (isOperator(player)) setSlot(player, smallLobby ? LOBBY_ADMIN_SLOT : ADMIN_MENU_SLOT, adminMenuItem());
}

void LobbyInventory::init() { gSubs.add(events::tick(), updateAdminItems); }

void LobbyInventory::shutdown() { gSubs.clear(); }

} // namespace xbf::game
