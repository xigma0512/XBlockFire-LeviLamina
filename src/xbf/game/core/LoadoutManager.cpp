#include "xbf/game/core/LoadoutManager.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/game/combat/CombatHooks.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/util/ItemStackFactory.h"

#include "ll/api/io/Logger.h"

#include <cmath>
#include <map>

namespace xbf::game {

int ThrowableMap::get(std::string const& productId) const {
    for (auto const& [id, amount] : mEntries) {
        if (id == productId) return amount;
    }
    return 0;
}

bool ThrowableMap::has(std::string const& productId) const {
    for (auto const& entry : mEntries) {
        if (entry.first == productId) return true;
    }
    return false;
}

void ThrowableMap::set(std::string const& productId, int amount) {
    for (auto& entry : mEntries) {
        if (entry.first == productId) {
            entry.second = amount;
            return;
        }
    }
    mEntries.emplace_back(productId, amount);
}

void ThrowableMap::erase(std::string const& productId) {
    for (auto it = mEntries.begin(); it != mEntries.end(); ++it) {
        if (it->first == productId) {
            mEntries.erase(it);
            return;
        }
    }
}

namespace LoadoutManager {

namespace {

constexpr const char* kProductNotFound = "shop.error.product_not_found";

std::map<PlayerId, PlayerLoadout>& loadouts() {
    static std::map<PlayerId, PlayerLoadout> map;
    return map;
}

ItemStack createProductItem(ItemShopProduct const& product) {
    if (product.itemActor) {
        auto actor = product.itemActor();
        if (actor) {
            ItemStack item = actor->item;
            if (lockModeOf(item) == ItemLockMode::None) setLockMode(item, ItemLockMode::LockInSlot);
            return item;
        }
    }

    return ItemStackFactory::create(ItemStackInfo{.type = product.itemStackTypeId, .lockMode = ItemLockMode::LockInSlot});
}

void applyHotbar(Player& player) {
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

    for (auto const& [productId, amount] : loadout.throwables.entries()) {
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

xbf::SubscriptionId gLeaveSub = 0;

} // namespace

void init() {
    gLeaveSub = events::playerLeave().subscribe([](Player& player) { remove(idOf(player)); });
    combatHooks().applyArmorReduction = [](Player& player, int damage) { return applyArmorReduction(player, damage); };
}

void shutdown() {
    if (gLeaveSub) events::playerLeave().unsubscribe(gLeaveSub);
    gLeaveSub = 0;
    combatHooks().applyArmorReduction = nullptr;
    loadouts().clear();
}

void initialize(Player& player) {
    PlayerLoadout loadout;
    loadout.secondary = "glock17";
    loadout.armorTier = ArmorTier::None;
    loadouts()[idOf(player)] = std::move(loadout);
}

void initializePlayer(Player& player) { initialize(player); }

void remove(PlayerId id) { loadouts().erase(id); }

void removePlayer(PlayerId id) { remove(id); }

PlayerLoadout& getLoadout(Player& player) {
    auto it = loadouts().find(idOf(player));
    if (it == loadouts().end()) {
        initialize(player);
        it = loadouts().find(idOf(player));
    }
    return it->second;
}

double getArmorReduction(Player& player) {
    auto armorTier = getLoadout(player).armorTier;
    if (armorTier == ArmorTier::Light) return 0.3;
    if (armorTier == ArmorTier::Heavy) return 0.45;
    return 0;
}

int applyArmorReduction(Player& player, int damage) {
    return (int)std::ceil(damage * (1 - getArmorReduction(player)));
}

int getThrowableAmount(Player& player, std::string const& productId) {
    return getLoadout(player).throwables.get(productId);
}

int getThrowableTotal(Player& player) {
    int total = 0;
    for (auto const& entry : getLoadout(player).throwables.entries()) total += entry.second;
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
    applyHotbar(player);
}

void removeThrowable(Player& player, std::string const& productId) {
    auto& loadout       = getLoadout(player);
    int   currentAmount = loadout.throwables.get(productId);

    if (currentAmount <= 1) loadout.throwables.erase(productId);
    else loadout.throwables.set(productId, currentAmount - 1);

    applyHotbar(player);
}

void clearThrowables(Player& player) {
    getLoadout(player).throwables.clear();
    applyHotbar(player);
}

LoadoutDescription describeLoadout(Player& player) {
    auto& loadout = getLoadout(player);

    LoadoutDescription out;
    if (loadout.primary) {
        auto const* p = ShopCatalogLookup::getProduct(*loadout.primary);
        // `getProduct(...)?.name` is undefined (rendered "undefined") for an unknown id.
        out.primary = p ? p->name : "undefined";
    } else {
        out.primary = "無";
    }
    {
        auto const* p = ShopCatalogLookup::getProduct(loadout.secondary);
        out.secondary = p ? p->name : "Glock17";
    }
    {
        auto const* p = ShopCatalogLookup::getArmorProduct(loadout.armorTier);
        out.armor = p ? p->name : "無護甲";
    }
    std::string joined;
    for (auto const& [productId, amount] : loadout.throwables.entries()) {
        auto const* p = ShopCatalogLookup::getProduct(productId);
        if (!joined.empty()) joined += ", ";
        joined += (p ? p->name : productId) + " x" + std::to_string(amount);
    }
    out.throwables = joined.empty() ? "None" : joined;
    return out;
}

ItemShopProduct const* requireItemProduct(std::string const& productId, ShopCategoryId category) {
    auto const* product = ShopCatalogLookup::getProduct(productId);
    if (!product || product->category != category) return nullptr;
    return product;
}

LoadoutError setPrimaryFree(Player& player, std::string const& productId) {
    auto const* product = requireItemProduct(productId, ShopCategoryId::Primary);
    if (!product) return std::string(kProductNotFound);
    getLoadout(player).primary = product->productId;
    applyHotbar(player);
    return std::nullopt;
}

LoadoutError setSecondaryFree(Player& player, std::string const& productId) {
    auto const* product = requireItemProduct(productId, ShopCategoryId::Secondary);
    if (!product) return std::string(kProductNotFound);
    getLoadout(player).secondary = product->productId;
    applyHotbar(player);
    return std::nullopt;
}

LoadoutError setArmorFree(Player& player, ArmorTier armorTier) {
    auto const* armorProduct = ShopCatalogLookup::getArmorProduct(armorTier);
    if (!armorProduct) return std::string(kProductNotFound);
    getLoadout(player).armorTier = armorProduct->armorTier;
    return std::nullopt;
}

void applyCurrentHotbar(Player& player) { applyHotbar(player); }

} // namespace LoadoutManager

} // namespace xbf::game
