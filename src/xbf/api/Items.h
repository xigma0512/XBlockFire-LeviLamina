#pragma once

#include "mc/world/item/ItemLockMode.h"
#include "mc/world/item/ItemStack.h"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class Player;

namespace xbf {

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
void setDyeColor(ItemStack& item, int rgb); // leather armor, 0xRRGGBB
void setSwiftSneak(ItemStack& item, int level); // leggings, 1 - 3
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
// Sends only this slot. setSlot() sends the whole inventory, which ends what the client does with the item in hand (a burst).
void             setSlotAlone(Player& player, int slot, ItemStack const& item);
void             clearSlot(Player& player, int slot);
// The functions below also cover what is not in one of the slots above: the off hand, the cursor and the crafting grid
// (the client puts the last two back into the inventory when it closes the screen). Their `slot` is kNotInInventory.
constexpr int kNotInInventory = -1;
// Removes every item `remove` returns true for. Not the armor.
void removeItems(Player& player, std::function<bool(ItemStack const& item, int slot)> const& remove);
void clearInventory(Player& player);
void clearItemType(Player& player, std::string const& type); // `clear @s <type>`
std::optional<int> findItem(Player& player, std::string const& type);
// Closes the screen of a chest, a crafting table, ... at once; does nothing for the player's own inventory.
void closeContainer(Player& player);
// The item being used right now (eaten, charged, planted, ...); nullptr when there is none.
ItemStack const* itemInUse(Player& player);
bool             isUsingItem(Player const& player);
void             stopUsingItem(Player& player);
int              selectedSlot(Player& player);
void             selectSlot(Player& player, int slot); // also on the client
ItemStack const& mainhandItem(Player& player);

Hotbar getHotbar(Player& player);                       // snapshot of slots 0..8
void   sendHotbar(Player& player, Hotbar const& hotbar); // writes all 9 slots

enum class ArmorSlot { Head = 0, Chest = 1, Legs = 2, Feet = 3 };
void setArmor(Player& player, ArmorSlot slot, ItemStack const& item);


} // namespace xbf
