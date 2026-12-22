#include "xbf/game/core/LoadoutManager.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/game/combat/weapon/GunActor.h"
#include "xbf/game/ui/hotbar/Hotbar.h"

#include "ll/api/io/Logger.h"

#include <cmath>
#include <map>

namespace xbf::game {

namespace LoadoutManager {

namespace {

constexpr const char* kProductNotFound = "shop.error.product_not_found";

std::map<PlayerId, PlayerLoadout>& loadouts() {
    static std::map<PlayerId, PlayerLoadout> map;
    return map;
}

xbf::SubscriptionId gLeaveSub = 0;

} // namespace

ItemStack createProductItem(ShopProduct const& product) {
    if (product.isGun()) return createGunActor(product.productId)->item;
    return makeItem(ItemSpec{.type = product.itemStackTypeId, .lockMode = ItemLockMode::LockInSlot});
}

void init() {
    gLeaveSub = events::playerLeave().subscribe([](Player& player) { loadouts().erase(idOf(player)); });
}

void shutdown() {
    if (gLeaveSub) events::playerLeave().unsubscribe(gLeaveSub);
    gLeaveSub = 0;
    loadouts().clear();
}

void initialize(Player& player) { loadouts()[idOf(player)] = {}; }

PlayerLoadout& getLoadout(Player& player) { return loadouts()[idOf(player)]; }

int applyArmorReduction(Player& player, int damage) {
    double reduction = 0;
    switch (getLoadout(player).armorTier) {
    case ArmorTier::None: break;
    case ArmorTier::Light: reduction = 0.3; break;
    case ArmorTier::Heavy: reduction = 0.45; break;
    }
    return (int)std::ceil(damage * (1 - reduction));
}

int getThrowableAmount(Player& player, std::string const& productId) {
    auto const& throwables = getLoadout(player).throwables;
    auto        it         = throwables.find(productId);
    return it == throwables.end() ? 0 : it->second;
}

int getThrowableTotal(Player& player) {
    int total = 0;
    for (auto const& entry : getLoadout(player).throwables) total += entry.second;
    return total;
}

bool isProductSelected(Player& player, ShopProduct const& product) {
    auto& loadout = getLoadout(player);

    if (product.category == ShopCategoryId::Primary) return loadout.primary == product.productId;
    if (product.category == ShopCategoryId::Secondary) return loadout.secondary == product.productId;
    if (product.category == ShopCategoryId::Throwable) return getThrowableAmount(player, product.productId) > 0;
    return loadout.armorTier == product.armorTier;
}

void clearPrimary(Player& player) {
    getLoadout(player).primary.reset();
    applyCurrentHotbar(player);
}

void removeThrowable(Player& player, std::string const& productId) {
    auto& throwables = getLoadout(player).throwables;
    auto  it         = throwables.find(productId);
    if (it != throwables.end() && --it->second <= 0) throwables.erase(it);
    applyCurrentHotbar(player);
}

void clearThrowables(Player& player) {
    getLoadout(player).throwables.clear();
    applyCurrentHotbar(player);
}

ShopProduct const* requireItemProduct(std::string const& productId, ShopCategoryId category) {
    auto const* product = ShopCatalogLookup::getProduct(productId);
    if (!product || product->category != category) return nullptr;
    return product;
}

LoadoutError setPrimaryFree(Player& player, std::string const& productId) {
    auto const* product = requireItemProduct(productId, ShopCategoryId::Primary);
    if (!product) return std::string(kProductNotFound);
    getLoadout(player).primary = product->productId;
    applyCurrentHotbar(player);
    return std::nullopt;
}

LoadoutError setSecondaryFree(Player& player, std::string const& productId) {
    auto const* product = requireItemProduct(productId, ShopCategoryId::Secondary);
    if (!product) return std::string(kProductNotFound);
    getLoadout(player).secondary = product->productId;
    applyCurrentHotbar(player);
    return std::nullopt;
}

LoadoutError setArmorFree(Player& player, ArmorTier armorTier) {
    auto const* armorProduct = ShopCatalogLookup::getArmorProduct(armorTier);
    if (!armorProduct) return std::string(kProductNotFound);
    getLoadout(player).armorTier = armorProduct->armorTier;
    return std::nullopt;
}

void applyCurrentHotbar(Player& player) {
    auto& loadout = getLoadout(player);
    auto  hotbar  = HotbarManager::getPlayerHotbar(player);

    if (loadout.primary) {
        if (auto const* product = requireItemProduct(*loadout.primary, ShopCategoryId::Primary)) {
            hotbar.items[0] = createProductItem(*product);
        } else {
            xbf::logger().error("LoadoutManager: {}", kProductNotFound);
            hotbar.items[0] = ItemStack{};
        }
    } else {
        hotbar.items[0] = ItemStack{};
    }

    if (auto const* product = requireItemProduct(loadout.secondary, ShopCategoryId::Secondary)) {
        hotbar.items[1] = createProductItem(*product);
    } else {
        xbf::logger().error("LoadoutManager: {}", kProductNotFound);
    }

    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable)) {
        hotbar.items[product->slot] = ItemStack{};
    }

    for (auto const& [productId, amount] : loadout.throwables) {
        auto const* product = requireItemProduct(productId, ShopCategoryId::Throwable);
        if (!product) {
            xbf::logger().error("LoadoutManager: {}", kProductNotFound);
            continue;
        }
        ItemStack item = createProductItem(*product);
        setAmount(item, amount);
        hotbar.items[product->slot] = std::move(item);
    }

    HotbarManager::sendHotbar(player, hotbar);
}

} // namespace LoadoutManager

} // namespace xbf::game
