#include "xbf/game/ui/form/shop/ShopListener.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/shop/ShopTypes.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::ShopListener {

namespace {
Subs gSubs;
}

void init() {
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        if (typeOf(ev.item) != SHOP_ITEM_ID) return;

        if (!MemberManager::includePlayer(ev.player)) return;

        gameroom().activeMode().openShop(ev.player);
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::ShopListener
