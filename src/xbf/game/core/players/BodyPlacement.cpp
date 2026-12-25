#include "xbf/game/core/players/BodyPlacement.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/Lifetime.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_map>

namespace xbf::game::BodyPlacement {

namespace {
Subs                               gSubs;
std::unordered_map<PlayerId, Vec3> gWaiting; // the dead

void place(Player& living, Vec3 const& pos) {
    teleport(living, pos);
    resetHealthToMax(living);
}

void update() {
    std::erase_if(gWaiting, [](auto const& entry) {
        auto* player = findPlayer(entry.first);
        if (!player) return true;
        if (!hasLivingBody(*player)) return false;
        place(*player, entry.second);
        return true;
    });
}
} // namespace

void init() { gSubs.add(events::tick(), update); }

void shutdown() {
    gSubs.clear();
    gWaiting.clear();
}

void put(Player& player, Vec3 const& pos) {
    if (hasLivingBody(player)) {
        gWaiting.erase(idOf(player));
        place(player, pos);
    } else {
        gWaiting[idOf(player)] = pos;
        teleport(player, pos); // for the chunks around it
    }
}

} // namespace xbf::game::BodyPlacement
