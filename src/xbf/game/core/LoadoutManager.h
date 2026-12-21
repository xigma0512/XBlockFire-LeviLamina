#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace xbf::game {

// LoadoutError (TS `class LoadoutError extends Error`): the original throws a lang key; without exceptions the
// mutating functions return the lang key of the error instead (nullopt = success). Callers translate it with
// L::translate(*error).
using LoadoutError = std::optional<std::string>;

// Insertion-ordered Map<productId, amount> (a TS Map keeps the first insertion position on overwrite and moves
// a key to the end after delete + set).
class ThrowableMap {
public:
    [[nodiscard]] int  get(std::string const& productId) const; // 0 when absent
    [[nodiscard]] bool has(std::string const& productId) const;
    void               set(std::string const& productId, int amount);
    void               erase(std::string const& productId);
    void               clear() { mEntries.clear(); }

    [[nodiscard]] std::vector<std::pair<std::string, int>> const& entries() const { return mEntries; }
    [[nodiscard]] bool                                            empty() const { return mEntries.empty(); }

private:
    std::vector<std::pair<std::string, int>> mEntries;
};

struct PlayerLoadout {
    std::optional<std::string> primary;
    std::string                secondary = "glock17";
    ArmorTier                  armorTier = ArmorTier::None;
    ThrowableMap               throwables;
};

struct LoadoutDescription {
    std::string primary;
    std::string secondary;
    std::string armor;
    std::string throwables;
};

// modules/core/LoadoutManager.ts. Keyed by PlayerId (the original keyed by Player object identity, so a rejoining
// player got a fresh loadout: the entry is dropped on playerLeave to keep that).
namespace LoadoutManager {

// Subscribes playerLeave and installs combatHooks().applyArmorReduction.
void init();
void shutdown();

void initialize(Player& player);
void initializePlayer(Player& player);
void remove(PlayerId id);
void removePlayer(PlayerId id);

// Lazily creates the default loadout. The reference stays valid until the entry is removed.
PlayerLoadout& getLoadout(Player& player);

double getArmorReduction(Player& player);
int    applyArmorReduction(Player& player, int damage);

int  getThrowableAmount(Player& player, std::string const& productId);
int  getThrowableTotal(Player& player);
bool isProductSelected(Player& player, ShopProduct const& product);

void clearPrimary(Player& player);
void removeThrowable(Player& player, std::string const& productId);
void clearThrowables(Player& player);

LoadoutDescription describeLoadout(Player& player);

// nullptr (and a LoadoutError key via the setters) when the product is missing or of another category.
ItemShopProduct const* requireItemProduct(std::string const& productId, ShopCategoryId category);

// A fresh item for a primary / secondary / throwable (guns get a new, fully loaded weapon actor).
ItemStack createProductItem(ItemShopProduct const& product);

LoadoutError setPrimaryFree(Player& player, std::string const& productId);
LoadoutError setSecondaryFree(Player& player, std::string const& productId);
// Does not touch the hotbar.
LoadoutError setArmorFree(Player& player, ArmorTier armorTier);

void applyCurrentHotbar(Player& player);

} // namespace LoadoutManager

} // namespace xbf::game
