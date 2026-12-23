#include "xbf/game/core/MatchCombatRules.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"

namespace xbf::game {

namespace {
// Deathmatch, and outside a match (debug weapons).
bool infiniteSpareAmmo() { return gameroom().gameMode() == GameModeEnum::Deathmatch || PhaseManager::inLobby(); }

std::optional<int> homeSlot(std::string const& gunId) {
    auto const* product = ShopCatalogLookup::getProduct(gunId);
    return product ? std::optional(product->slot) : std::nullopt;
}
} // namespace

CombatRules matchCombatRules() {
    return CombatRules{
        .inLobby           = PhaseManager::inLobby,
        .infiniteSpareAmmo = infiniteSpareAmmo,
        .applyArmor        = LoadoutManager::applyArmorReduction,
        .homeSlot          = homeSlot,
        .isThrowable       = [](std::string const& itemTypeId) {
            return ShopCatalogLookup::getThrowable(itemTypeId) != nullptr;
        },
    };
}

} // namespace xbf::game
