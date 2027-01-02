#include "xbf/game/ui/form/shop/ShopListener.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/ui/form/shop/BombPlantShop.h"
#include "xbf/game/ui/form/shop/DeathmatchShop.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::ShopListener {

namespace {
Subs gSubs;

// Next tick: the item is still being used now.
void openShop(Player& player) {
    auto& mode   = Rooms::of(player).activeMode();
    auto  modeId = mode.modeId();
    auto* closed = mode.shopClosedReason(player);
    scheduler().run([id = idOf(player), modeId, closed] {
        auto* p = findPlayer(id);
        if (!p) return;
        if (closed) return sendMessage(*p, cat(FC::Red, L::translate(closed)));
        switch (modeId) {
        case GameModeEnum::BombPlant: return Shop::openShop(*p);
        case GameModeEnum::Deathmatch: return DeathmatchShop::open(*p);
        }
    });
}
} // namespace

void init() {
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        if (typeOf(ev.item) != ItemIds::Shop) return;

        if (!MemberManager::includePlayer(ev.player)) return;

        openShop(ev.player);
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::ShopListener
