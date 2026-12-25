#include "xbf/game/combat/TeamArmor.h"

#include "xbf/api/Items.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <utility>

namespace xbf::game::TeamArmor {

namespace {
constexpr int kAttackerColor = 0xFBAC2D; // orange
constexpr int kDefenderColor = 0x3AB3DA; // light blue
} // namespace

void equip(Player& player) {
    auto team = MemberManager::getPlayerTeam(player);
    if (team != TeamEnum::Attacker && team != TeamEnum::Defender) return;
    int color = team == TeamEnum::Attacker ? kAttackerColor : kDefenderColor;

    constexpr std::pair<ArmorSlot, char const*> pieces[] = {
        {ArmorSlot::Head, "minecraft:leather_helmet"},
        {ArmorSlot::Chest, "minecraft:leather_chestplate"},
        {ArmorSlot::Legs, "minecraft:leather_leggings"},
        {ArmorSlot::Feet, "minecraft:leather_boots"},
    };
    for (auto const& [slot, type] : pieces) {
        ItemStack item = makeItem(type, 1, ItemLockMode::LockInSlot);
        setDyeColor(item, color);
        if (int level = WeaponSettings::get().swiftSneakLevel; slot == ArmorSlot::Legs && level > 0) setSwiftSneak(item, level);
        setArmor(player, slot, item);
    }
}

void remove(Player& player) {
    for (auto slot : {ArmorSlot::Head, ArmorSlot::Chest, ArmorSlot::Legs, ArmorSlot::Feet}) setArmor(player, slot, ItemStack{});
}

} // namespace xbf::game::TeamArmor
