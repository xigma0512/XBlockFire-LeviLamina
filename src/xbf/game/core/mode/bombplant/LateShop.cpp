#include "xbf/game/core/mode/bombplant/LateShop.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/core/shop/ShopTypes.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/event/GameEvents.h"

#include "mc/world/actor/player/Player.h"

#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace xbf::game::LateShop {

namespace {
struct Entry {
    RoomId        room;
    Vec3          start;
    std::uint64_t endTick;
    bool          closed = false; // only the item is left to remove
};

Subs                                gSubs;
std::unordered_map<PlayerId, Entry> gEntries;

void close(Player& player, Entry& entry) {
    if (entry.closed) return;
    entry.closed = true;
    closeAllForms(player);
}

bool walkedAway(Player& player, Entry const& entry) {
    Vec3 now = location(player);
    return std::hypot(now.x - entry.start.x, now.z - entry.start.z) > BombPlantConfig::LATE_SHOP_RANGE;
}

void update() {
    for (auto it = gEntries.begin(); it != gEntries.end();) {
        auto* player = findPlayer(it->first);
        if (!player) {
            it = gEntries.erase(it);
            continue;
        }
        auto& entry = it->second;
        if (scheduler().currentTick() >= entry.endTick || !prop::isAlive(*player).value_or(false)
            || walkedAway(*player, entry))
            close(*player, entry);
        // Removing the item sends the inventory again: not while the trigger is held.
        if (entry.closed && !itemInUse(*player)) {
            clearItemType(*player, ItemIds::Shop);
            it = gEntries.erase(it);
            continue;
        }
        ++it;
    }
}
} // namespace

void init() {
    gSubs.add(events::tick(), update);
    gSubs.add(gameEvents::leavingRoom(), [](Player& player) { gEntries.erase(idOf(player)); });
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        if (typeOf(ev.item) == ItemIds::Shop) return;
        auto it = gEntries.find(idOf(ev.player));
        if (it != gEntries.end()) close(ev.player, it->second);
    });
}

void shutdown() {
    gSubs.clear();
    gEntries.clear();
}

void open(RoomId room, Player& player) {
    gEntries[idOf(player)] = Entry{room, location(player), scheduler().currentTick() + BombPlantConfig::LATE_SHOP_TIME};
}

void closeAll(RoomId room) {
    std::erase_if(gEntries, [room](auto& item) {
        auto& [id, entry] = item;
        if (entry.room != room) return false;
        if (auto* player = findPlayer(id)) {
            close(*player, entry);
            clearItemType(*player, ItemIds::Shop);
        }
        return true;
    });
}

bool isOpen(Player& player) {
    auto it = gEntries.find(idOf(player));
    return it != gEntries.end() && !it->second.closed;
}

} // namespace xbf::game::LateShop
