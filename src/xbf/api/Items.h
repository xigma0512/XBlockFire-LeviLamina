#pragma once

#include "mc/world/item/ItemLockMode.h"
#include "mc/world/item/ItemStack.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

class Player;

namespace xbf {

// Mirrors utils/ItemStackFactory.new(): {typeId, amount, nametag, lore, keepOnDeath, lockMode}.
struct ItemSpec {
    std::string                type;
    int                        amount = 1;
    std::optional<std::string> nameTag;
    std::vector<std::string>   lore;
    bool                       keepOnDeath = false;
    ItemLockMode               lockMode    = ItemLockMode::None;
};

ItemStack makeItem(ItemSpec const& spec);
ItemStack makeItem(std::string const& type, int amount = 1, ItemLockMode lockMode = ItemLockMode::None);

[[nodiscard]] bool        isEmpty(ItemStack const& item);
[[nodiscard]] std::string typeOf(ItemStack const& item); // "" when empty
[[nodiscard]] int         amountOf(ItemStack const& item);
void                      setAmount(ItemStack& item, int amount);
void                      setLockMode(ItemStack& item, ItemLockMode mode);
[[nodiscard]] ItemLockMode lockModeOf(ItemStack const& item);
void                      setKeepOnDeath(ItemStack& item, bool keep);
void                      setNameTag(ItemStack& item, std::optional<std::string> const& name);
void                      setLore(ItemStack& item, std::vector<std::string> const& lore);
// Getters (empty optional / empty list / false when unset).
[[nodiscard]] std::optional<std::string> nameTagOf(ItemStack const& item);
[[nodiscard]] std::vector<std::string>   loreOf(ItemStack const& item);
[[nodiscard]] bool                       keepOnDeathOf(ItemStack const& item);

// Custom string data stored in the item's user NBT (survives copies of the stack).
[[nodiscard]] std::optional<std::string> getItemData(ItemStack const& item, std::string const& key);
void                                     setItemData(ItemStack& item, std::string const& key, std::string const& value);

// ---- player inventory (container slots 0..35, hotbar 0..8) ----------------
constexpr int kHotbarSize = 9;
using Hotbar              = std::array<ItemStack, kHotbarSize>;

int              inventorySize(Player& player);
ItemStack const& getSlot(Player& player, int slot);
void             setSlot(Player& player, int slot, ItemStack const& item);
void             clearSlot(Player& player, int slot);
void             clearInventory(Player& player);                          // container.clearAll()
void             clearItemType(Player& player, std::string const& type);  // `clear @s <type>`
std::optional<int> findItem(Player& player, std::string const& type);     // container.find()
int              selectedSlot(Player& player);
ItemStack const& mainhandItem(Player& player);

Hotbar getHotbar(Player& player);                       // snapshot of slots 0..8
void   sendHotbar(Player& player, Hotbar const& hotbar); // writes all 9 slots

enum class ArmorSlot { Head = 0, Chest = 1, Legs = 2, Feet = 3 };
void setArmor(Player& player, ArmorSlot slot, ItemStack const& item);

void refreshInventory(Player& player);

// Item stored in a block container (e.g. chest) in the given dimension. Empty optional if unavailable.
std::optional<ItemStack> getContainerItem(int dimId, int x, int y, int z, int slot);

} // namespace xbf
