#include "xbf/game/combat/weapon/systems/ItemRaise.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/ui/hud/views/GunFireCooldownView.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <unordered_map>

namespace xbf::game::ItemRaise {

namespace {
constexpr int         RAISE_MS               = 400; // like the pistols
constexpr const char* GRENADE_RAISE_SOUND_ID = "xblockfire.raise.grenade";

struct State {
    TaskId task = kNoTask; // running = still being raised
};

Subs                                gSubs;
std::unordered_map<PlayerId, State> gStates;

bool isGrenade(ItemStack const& item) {
    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable))
        if (product->itemStackTypeId == typeOf(item)) return true;
    return false;
}

void setRaised(Player& player, bool raised) {
    if (prop::nativeBool(player, prop::kItemRaised) != raised) prop::setNative(player, prop::kItemRaised, raised);
}

void onSlotChange(Player& player, int newSlot) {
    PlayerId id    = idOf(player);
    auto&    state = gStates[id];
    if (state.task != kNoTask) preciseClock::scheduler().clearRun(state.task);
    state = State{};

    auto const& item    = getSlot(player, newSlot);
    bool        grenade = !isEmpty(item) && isGrenade(item);
    bool        raise   = grenade || (!isEmpty(item) && (KnifeSystem::isKnife(item) || typeOf(item) == ItemIds::C4));
    setRaised(player, !raise);
    if (!raise) return;

    state.task = preciseClock::scheduler().runTimeout(
        [id] {
            gStates[id].task = kNoTask;
            if (auto* p = findPlayer(id)) setRaised(*p, true);
        },
        preciseClock::steps(RAISE_MS)
    );
    GunFireCooldownView::startRaise(player, RAISE_MS);
    if (grenade) Sound::playTo(GRENADE_RAISE_SOUND_ID, player);
}
} // namespace

void init() {
    gSubs.add(events::hotbarSlotChange(), [](Player& player, int, int newSlot) { onSlotChange(player, newSlot); });
    // the property is saved with the player: leaving during a raise would keep it false
    gSubs.add(events::playerJoin(), [](Player& player) { setRaised(player, true); });
    gSubs.add(events::playerLeave(), [](Player& player) {
        auto it = gStates.find(idOf(player));
        if (it == gStates.end()) return;
        if (it->second.task != kNoTask) preciseClock::scheduler().clearRun(it->second.task);
        gStates.erase(it);
    });
}

void shutdown() {
    gSubs.clear();
    for (auto& [id, state] : gStates)
        if (state.task != kNoTask) preciseClock::scheduler().clearRun(state.task);
    gStates.clear();
}

bool isRaised(Player& player) {
    // an item used in the very tick it was selected is not raised yet
    if (events::slotChangePending(player)) return false;
    auto it = gStates.find(idOf(player));
    return it == gStates.end() || it->second.task == kNoTask;
}

} // namespace xbf::game::ItemRaise
