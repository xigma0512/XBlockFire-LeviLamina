#include "xbf/api/Items.h"

#include "xbf/api/Server.h"

#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/deps/shared_types/legacy/actor/ArmorSlot.h"
#include "mc/safety/RedactableString.h"
#include "mc/server/ServerPlayer.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/containers/managers/models/ContainerManagerModel.h"
#include "mc/world/item/ItemLockHelper.h"

#include <memory>

namespace xbf {

ItemStack makeItem(ItemSpec const& spec) {
    ItemStack item;
    item.reinit(spec.type, spec.amount, 0);
    if (item.isNull()) return item;
    if (spec.nameTag) setNameTag(item, spec.nameTag);
    if (!spec.lore.empty()) setLore(item, spec.lore);
    if (spec.keepOnDeath) setKeepOnDeath(item, true);
    if (spec.lockMode != ItemLockMode::None) setLockMode(item, spec.lockMode);
    return item;
}

ItemStack makeItem(std::string const& type, int amount, ItemLockMode lockMode) {
    return makeItem(ItemSpec{.type = type, .amount = amount, .lockMode = lockMode});
}

bool        isEmpty(ItemStack const& item) { return item.isNull() || item.mCount == 0; }
std::string typeOf(ItemStack const& item) { return isEmpty(item) ? std::string{} : item.getTypeName(); }
int         amountOf(ItemStack const& item) { return isEmpty(item) ? 0 : (int)item.mCount; }
void        setAmount(ItemStack& item, int amount) { item.set(amount); }

// BDS 26.60 no longer exports ItemLockHelper::setItemLockMode; lock mode lives in the
// "minecraft:item_lock" byte tag (same tag ItemLockHelper::getItemLockMode reads).
void setLockMode(ItemStack& item, ItemLockMode mode) {
    if (!item.mUserData) item.setUserData(std::make_unique<CompoundTag>());
    if (mode == ItemLockMode::None) item.mUserData->erase("minecraft:item_lock");
    else item.mUserData->putByte("minecraft:item_lock", static_cast<uchar>(mode));
}

ItemLockMode lockModeOf(ItemStack const& item) { return ItemLockHelper::getItemLockMode(item); }

void setDyeColor(ItemStack& item, int rgb) {
    if (!item.mUserData) item.setUserData(std::make_unique<CompoundTag>());
    item.mUserData->putInt("customColor", static_cast<int>(0xFF000000u | static_cast<unsigned>(rgb)));
}

void setKeepOnDeath(ItemStack& item, bool keep) {
    if (!item.mUserData) item.setUserData(std::make_unique<CompoundTag>());
    if (keep) item.mUserData->putByte("minecraft:keep_on_death", 1);
    else item.mUserData->erase("minecraft:keep_on_death");
}

void setNameTag(ItemStack& item, std::optional<std::string> const& name) {
    if (name) item.setCustomName(Bedrock::Safety::RedactableString(*name));
    else item.resetHoverName();
}

void setLore(ItemStack& item, std::vector<std::string> const& lore) { item.setCustomLore(lore); }

std::optional<std::string> nameTagOf(ItemStack const& item) {
    if (isEmpty(item)) return std::nullopt;
    auto name = item.getCustomName();
    if (name.empty()) return std::nullopt;
    return name;
}

std::vector<std::string> loreOf(ItemStack const& item) {
    if (isEmpty(item)) return {};
    return item.getCustomLore();
}

bool keepOnDeathOf(ItemStack const& item) {
    if (isEmpty(item) || !item.mUserData) return false;
    return item.mUserData->get("minecraft:keep_on_death") != nullptr;
}

std::optional<std::string> getItemData(ItemStack const& item, std::string const& key) {
    if (isEmpty(item) || !item.mUserData) return std::nullopt;
    auto const* tag = item.mUserData->get(key);
    if (!tag || tag->getId() != Tag::Type::String) return std::nullopt;
    return std::string(static_cast<StringTag const&>(*tag));
}

void setItemData(ItemStack& item, std::string const& key, std::string const& value) {
    if (!item.mUserData) item.setUserData(std::make_unique<CompoundTag>());
    item.mUserData->putString(key, value);
}

int inventorySize(Player& player) { return player.getInventory().getContainerSize(); }

ItemStack const& getSlot(Player& player, int slot) { return player.getInventory().getItem(slot); }

void setSlot(Player& player, int slot, ItemStack const& item) {
    auto& inv = player.getInventory();
    inv.setItem(slot, item);
    inv.setContainerChanged(slot);
    player.refreshInventory();
}

void clearSlot(Player& player, int slot) { setSlot(player, slot, ItemStack{}); }

void clearInventory(Player& player) {
    player.getInventory().removeAllItems();
    player.refreshInventory();
}

void clearItemType(Player& player, std::string const& type) {
    auto& inv     = player.getInventory();
    bool  changed = false;
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        if (typeOf(inv.getItem(i)) == type) {
            inv.setItem(i, ItemStack{});
            inv.setContainerChanged(i);
            changed = true;
        }
    }
    if (changed) player.refreshInventory();
}

std::optional<int> findItem(Player& player, std::string const& type) {
    auto& inv = player.getInventory();
    for (int i = 0; i < inv.getContainerSize(); ++i) {
        if (typeOf(inv.getItem(i)) == type) return i;
    }
    return std::nullopt;
}

void closeContainer(Player& player) {
    auto const& manager = player.mContainerManager;
    if (!manager || player.isSimulatedPlayer()) return;
    using SharedTypes::Legacy::ContainerType;
    auto type = manager->getContainerType();
    if (type == ContainerType::None || type == ContainerType::Inventory || type == ContainerType::Hud) return;
    static_cast<ServerPlayer&>(player).initiateContainerClose();
}

int              selectedSlot(Player& player) { return player.getSelectedItemSlot(); }
ItemStack const& mainhandItem(Player& player) { return player.getSelectedItem(); }

Hotbar getHotbar(Player& player) {
    Hotbar hb;
    auto&  inv = player.getInventory();
    for (int i = 0; i < kHotbarSize; ++i) hb[i] = inv.getItem(i);
    return hb;
}

void sendHotbar(Player& player, Hotbar const& hotbar) {
    auto& inv = player.getInventory();
    for (int i = 0; i < kHotbarSize; ++i) {
        inv.setItem(i, hotbar[i]);
        inv.setContainerChanged(i);
    }
    player.refreshInventory();
}

void setArmor(Player& player, ArmorSlot slot, ItemStack const& item) {
    player.setArmor(static_cast<SharedTypes::Legacy::ArmorSlot>((int)slot), item);
    player.refreshInventory();
}


} // namespace xbf
