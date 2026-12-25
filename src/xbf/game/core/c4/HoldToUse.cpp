#include "xbf/game/core/c4/HoldToUse.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <unordered_set>

namespace xbf::game::HoldToUse {

namespace {
std::unordered_set<PlayerId> gHeld;
}

bool isHolding(Player& player, std::string const& itemType) {
    if (!hasLivingBody(player)) return false;
    auto const* used = itemInUse(player);
    return used && typeOf(*used) == itemType && typeOf(mainhandItem(player)) == itemType;
}

void start(Player& player) {
    if (gHeld.insert(idOf(player)).second) setInputPermission(player, "lateral_movement", false);
}

void stop(PlayerId id) {
    if (!gHeld.erase(id)) return;
    if (auto* player = findPlayer(id)) setInputPermission(*player, "lateral_movement", true);
}

bool isKeptInPlace(PlayerId id) { return gHeld.contains(id); }

} // namespace xbf::game::HoldToUse
