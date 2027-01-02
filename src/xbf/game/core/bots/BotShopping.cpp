#include "xbf/game/core/Room.h"
#include "xbf/game/core/bots/BotShopping.h"

#include "xbf/api/Math.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchShopRules.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>

namespace xbf::game::BotShopping {

namespace {
using Products = std::vector<ShopProduct const*>;

Products shuffled(ShopCategoryId category) {
    Products products = ShopCatalogLookup::getProductsByCategory(category);
    for (std::size_t i = products.size(); i > 1; --i) std::swap(products[i - 1], products[(std::size_t)(math::random() * i)]);
    return products;
}

// One of these in a team is enough: they do not hold a site alone.
bool isSpecial(ShopProduct const& gun) { return gun.role == GunRole::Far || gun.productId == "sg200" || gun.productId == "m249"; }

bool teamHasSpecial(Player& bot, ShopProduct const& gun) {
    for (auto* other : MemberManager::getPlayers(MemberManager::roomOf(bot), {.team = MemberManager::getPlayerTeam(bot)})) {
        auto const& primary = LoadoutManager::getLoadout(*other).primary;
        auto const* theirs  = other != &bot && primary ? ShopCatalogLookup::getProduct(*primary) : nullptr;
        if (theirs && isSpecial(*theirs) && theirs->role == gun.role) return true;
    }
    return false;
}

void addThrowables(Player& bot, int count, int limit) {
    for (auto const* product : shuffled(ShopCategoryId::Throwable)) {
        if (count <= 0) return;
        if (!BombPlantShopRules::canAddThrowable(bot, *product, limit)) continue;
        if (!BombPlantShopRules::toggle(bot, *product, false, limit)) --count;
    }
}
} // namespace

void buyForRound(Player& bot) {
    int limit = BombPlantShopRules::pointLimit(Rooms::of(bot));
    for (auto const* gun : shuffled(ShopCategoryId::Primary)) {
        if (LoadoutManager::getLoadout(bot).primary) break;
        if (!isSpecial(*gun) || !teamHasSpecial(bot, *gun)) BombPlantShopRules::toggle(bot, *gun, false, limit);
    }
    bool hasPrimary = LoadoutManager::getLoadout(bot).primary.has_value();
    if (!hasPrimary && math::random() < 0.7) {
        auto pistols = shuffled(ShopCategoryId::Secondary);
        BombPlantShopRules::toggle(bot, *pistols.front(), false, limit);
    }
    auto const* light = ShopCatalogLookup::getArmorProduct(ArmorTier::Light);
    // before heavy armor, or it takes all of the points, but light armor must stay possible
    addThrowables(bot, hasPrimary ? 2 : 1, limit - (light ? light->pointCost : 0));
    for (auto tier : {ArmorTier::Heavy, ArmorTier::Light}) {
        auto const* armor = ShopCatalogLookup::getArmorProduct(tier);
        if (LoadoutManager::getLoadout(bot).armorTier == ArmorTier::None && armor) BombPlantShopRules::toggle(bot, *armor, false, limit);
    }
    addThrowables(bot, 2, limit);
}

void chooseGun(Player& bot) { DeathmatchShopRules::choose(bot, *shuffled(ShopCategoryId::Primary).front()); }

} // namespace xbf::game::BotShopping
