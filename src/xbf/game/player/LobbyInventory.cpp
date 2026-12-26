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
    for (auto* player : MemberManager::getPlayers()) {
        if (typeOf(getSlot(*player, LOBBY_MENU_SLOT)) != ItemIds::LobbyMenu) continue; // has the equipment of a match
        bool has = typeOf(getSlot(*player, ADMIN_MENU_SLOT)) == ItemIds::AdminMenu;
        if (has != isOperator(*player)) setSlotAlone(*player, ADMIN_MENU_SLOT, has ? ItemStack{} : adminMenuItem());
    }
}
} // namespace

void setupLobbyPlayer(Player& player) {
    clearInventory(player);
    setSlot(player, LOBBY_MENU_SLOT, menuItem(ItemIds::LobbyMenu, "menu.title"));
    if (isOperator(player)) setSlot(player, ADMIN_MENU_SLOT, adminMenuItem());
}

void LobbyInventory::init() { gSubs.add(events::tick(), updateAdminItems); }

void LobbyInventory::shutdown() { gSubs.clear(); }

} // namespace xbf::game
