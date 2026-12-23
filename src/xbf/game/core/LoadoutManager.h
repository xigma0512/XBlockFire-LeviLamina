#pragma once

#include "xbf/api/Items.h"
#include "xbf/api/Server.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"

#include <map>
#include <optional>
#include <string>

namespace xbf::game {

// The mutating functions return the lang key of the error (nullopt = success). Callers translate it with
// L::translate(*error).
using LoadoutError = std::optional<std::string>;

// Free, always there: what a refunded or too expensive pistol falls back to.
inline constexpr char const* DEFAULT_SECONDARY = "glock17";

struct PlayerLoadout {
    std::optional<std::string> primary;
    std::string                secondary = DEFAULT_SECONDARY;
    ArmorTier                  armorTier = ArmorTier::None;
    std::map<std::string, int> throwables; // product id -> amount, never 0
};

// Keyed by PlayerId. The entry is dropped on playerLeave: a rejoining player gets a fresh loadout.
namespace LoadoutManager {

void init();
void shutdown();

// Back to the default loadout.
void initialize(Player& player);

// Lazily creates the default loadout. The reference stays valid until the player leaves.
PlayerLoadout& getLoadout(Player& player);

int applyArmorReduction(Player& player, int damage);

int  getThrowableAmount(Player& player, std::string const& productId);
int  getThrowableTotal(Player& player);
bool isProductSelected(Player& player, ShopProduct const& product);

// Everything that changes the loadout hands out the changed part at once: a new gun is fully loaded and ends the one it
// replaces, throwables leave the guns alone.
void clearPrimary(Player& player);
void addThrowable(Player& player, std::string const& productId); // no check of the product or its limits
void removeThrowable(Player& player, std::string const& productId);

// nullptr (and a LoadoutError key via the setters) when the product is missing or of another category.
ShopProduct const* requireItemProduct(std::string const& productId, ShopCategoryId category);

// A fresh item for a primary / secondary / throwable (guns get a new, fully loaded weapon actor).
ItemStack createProductItem(ShopProduct const& product);

LoadoutError setPrimaryFree(Player& player, std::string const& productId);
LoadoutError setSecondaryFree(Player& player, std::string const& productId);
// Does not touch the hotbar.
LoadoutError setArmorFree(Player& player, ArmorTier armorTier);

// Hands out the whole loadout again, with new guns.
void applyCurrentHotbar(Player& player);

} // namespace LoadoutManager

} // namespace xbf::game
