#include "xbf/game/player/MemberManager.h"
#include "xbf/game/core/LoadoutManager.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/game/combat/weapon/GunActor.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/shop/ShopCatalog.h"

#include "ll/api/io/Logger.h"

#include <array>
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

constexpr int kPrimarySlot   = 0;
constexpr int kSecondarySlot = 1;

struct Parts {
    bool primary    = false;
    bool secondary  = false;
    bool throwables = false;
};

ItemStack newItem(std::string const& productId, ShopCategoryId category, RoomId room) {
    if (auto const* product = requireItemProduct(productId, category)) return createProductItem(*product, room);
    xbf::logger().error("LoadoutManager: {}", kProductNotFound);
    return {};
}

void putThrowables(IHotbar& hotbar, PlayerLoadout const& loadout, RoomId room) {
    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable)) {
        auto it = loadout.throwables.find(product->productId);
        hotbar.items[product->slot] = ItemStack{};
        if (it == loadout.throwables.end()) continue;
        hotbar.items[product->slot] = createProductItem(*product, room);
        setAmount(hotbar.items[product->slot], it->second);
    }
}

// Puts these parts of the loadout into the hotbar. The guns are new, and end the player's old ones of the same slot.
// Whatever comes into the player's hand this way is raised like after a slot change.
void handOut(Player& player, Parts parts) {
    int         inHand  = selectedSlot(player);
    std::string oldType = typeOf(getSlot(player, inHand));
    // also the guns in slot 0 and 1 before they end
    std::array oldGuns = {ActorManager::getActor(getSlot(player, kPrimarySlot)), ActorManager::getActor(getSlot(player, kSecondarySlot))};

    if (parts.primary) PlayerInventory::retireGuns(player, kPrimarySlot);
    if (parts.secondary) PlayerInventory::retireGuns(player, kSecondarySlot);

    auto const& loadout = getLoadout(player);
    auto        hotbar  = HotbarManager::getPlayerHotbar(player);
    RoomId      room    = MemberManager::roomOf(player);
    if (parts.primary) {
        hotbar.items[kPrimarySlot] = loadout.primary ? newItem(*loadout.primary, ShopCategoryId::Primary, room) : ItemStack{};
    }
    if (parts.secondary) hotbar.items[kSecondarySlot] = newItem(loadout.secondary, ShopCategoryId::Secondary, room);
    if (parts.throwables) putThrowables(hotbar, loadout, room);
    for (int slot : {kPrimarySlot, kSecondarySlot}) {
        auto gun = ActorManager::getActor(hotbar.items[slot]);
        if (gun && oldGuns[slot] && gun != oldGuns[slot]) gun->takeOverFiring(*oldGuns[slot]); // buying is no way around it
    }
    HotbarManager::sendHotbar(player, hotbar);

    if ((parts.primary && inHand == kPrimarySlot) || (parts.secondary && inHand == kSecondarySlot)) {
        GunRaiseSystem::itemChanged(player, hotbar.items[inHand]);
    } else if (parts.throwables && typeOf(hotbar.items[inHand]) != oldType) {
        ItemRaise::itemChanged(player);
    }
}

} // namespace

ItemStack createProductItem(ShopProduct const& product, RoomId room) {
    if (product.isGun()) return createGunActor(product.productId, room)->item;
    return makeItem(ItemSpec{.type = product.itemStackTypeId, .lockMode = ItemLockMode::LockInSlot});
}

void init() {
    gLeaveSub = events::playerLeave().subscribe([](Player& player) {
        loadouts().erase(idOf(player));
        PlayerInventory::retireAllGuns(player);
    });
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
    case ArmorTier::Light: reduction = 0.2; break;
    case ArmorTier::Heavy: reduction = 0.35; break;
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
    handOut(player, {.primary = true});
}

void removeThrowable(Player& player, std::string const& productId) {
    auto& throwables = getLoadout(player).throwables;
    auto  it         = throwables.find(productId);
    if (it != throwables.end() && --it->second <= 0) throwables.erase(it);
    handOut(player, {.throwables = true});
}

void addThrowable(Player& player, std::string const& productId) {
    ++getLoadout(player).throwables[productId];
    handOut(player, {.throwables = true});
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
    handOut(player, {.primary = true});
    return std::nullopt;
}

LoadoutError setSecondaryFree(Player& player, std::string const& productId) {
    auto const* product = requireItemProduct(productId, ShopCategoryId::Secondary);
    if (!product) return std::string(kProductNotFound);
    getLoadout(player).secondary = product->productId;
    handOut(player, {.secondary = true});
    return std::nullopt;
}

LoadoutError setArmorFree(Player& player, ArmorTier armorTier) {
    auto const* armorProduct = ShopCatalogLookup::getArmorProduct(armorTier);
    if (!armorProduct) return std::string(kProductNotFound);
    getLoadout(player).armorTier = armorProduct->armorTier;
    return std::nullopt;
}

void applyCurrentHotbar(Player& player) {
    handOut(player, {.primary = true, .secondary = true, .throwables = true});
}

} // namespace LoadoutManager

} // namespace xbf::game
