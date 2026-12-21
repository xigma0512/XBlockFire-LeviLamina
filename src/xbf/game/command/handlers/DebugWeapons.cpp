#include "xbf/game/command/handlers/DebugWeapons.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandSelector.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

namespace xbf::game::DebugWeaponCommand {

using RoomCommand::CommandResult;

namespace {

CommandResult ok(std::string text) { return CommandResult{cat(FC::Gray, ">> ", FC::Yellow, text), 0}; }
CommandResult fail(std::string text) { return CommandResult{cat(FC::Gray, ">> ", FC::Red, text), 1}; }

// While a transition runs the old (idle) phase is still current, but the match is already handing out its hotbars.
bool allowed() { return PhaseManager::inLobby() && !PhaseManager::isPhaseTransitioning(); }

// The gun in hand is about to be replaced: end what it was doing.
void stopUsingGun(Player& player) {
    PlayerId id = idOf(player);
    gunRuntimeState().stopFiring(id);
    gunRuntimeState().clearPendingReleaseFire(id);
    if (auto session = gunRuntimeState().cancelReload(id)) {
        if (session->reloadSound) stopSound(player, *session->reloadSound);
        prop::setNative(player, prop::kStateReload, std::string(GunReloadState::Fail));
    }
}

void emptySlot(ItemStack& slot) {
    if (auto actor = ActorManager::getActor(slot)) ActorManager::removeActor(actor->uuid);
    slot = ItemStack{};
}

bool isWeapon(ShopProduct const& product) { return product.category != ShopCategoryId::Armor; }

ShopProduct previewGun(std::string const& id, std::string name, ShopCategoryId category) {
    ShopProduct p;
    p.productId       = id;
    p.category        = category;
    p.name            = std::move(name);
    p.slot            = category == ShopCategoryId::Primary ? 0 : 1;
    p.maxAmount       = 1;
    p.itemStackTypeId = "xblockfire:" + id;
    p.iconPath        = "textures/items/gun/" + id;
    return p;
}

ShopProduct const* findWeapon(std::string const& productId) {
    for (auto const& gun : previewGuns())
        if (gun.productId == productId) return &gun;
    auto const* product = ShopCatalogLookup::getProduct(productId);
    return product && isWeapon(*product) ? product : nullptr;
}

// Is this one of the items give() hands out for that slot (not something the player put there)?
bool holdsProduct(ItemStack const& item, ShopProduct const& product) {
    if (isEmpty(item)) return false;
    if (auto actor = ActorManager::getActor(item)) return actor->typeId == product.productId;
    return !product.itemStackTypeId.empty() && typeOf(item) == product.itemStackTypeId;
}

std::string namesOf(std::vector<Player*> const& players) {
    std::string names;
    for (auto* p : players) names += (names.empty() ? "" : ", ") + nameOf(*p);
    return names;
}

} // namespace

std::vector<ShopProduct> const& previewGuns() {
    static std::vector<ShopProduct> const guns = {
        previewGun("ump45", "UMP45", ShopCategoryId::Primary),
        previewGun("mdr", "MDR", ShopCategoryId::Primary),
        previewGun("m249", "M249", ShopCategoryId::Primary),
        previewGun("ssg08", "SSG 08", ShopCategoryId::Primary),
        previewGun("sawed_off", "Sawed-off", ShopCategoryId::Primary),
        previewGun("skorpion", "Skorpion", ShopCategoryId::Secondary),
        previewGun("python", "Python", ShopCategoryId::Secondary),
        previewGun("usp_s", "USP-S", ShopCategoryId::Secondary),
    };
    return guns;
}

CommandResult give(std::vector<Player*> const& players, std::string const& productId) {
    if (!allowed()) return fail(L::translate("debug.in_match"));
    if (players.empty()) return fail(L::translate("debug.no_player"));
    auto const* product = findWeapon(productId);
    if (!product) return fail(L::translate("shop.error.product_not_found"));

    for (auto* player : players) {
        stopUsingGun(*player);

        auto  hotbar = HotbarManager::getPlayerHotbar(*player);
        auto& slot   = hotbar.items[product->slot];
        emptySlot(slot);
        slot = LoadoutManager::createProductItem(*product);
        setAmount(slot, product->maxAmount);
        auto actor = ActorManager::getActor(slot);
        HotbarManager::sendHotbar(*player, hotbar);

        prop::setNative(*player, prop::kCanUseItem, true); // off outside a match; every match start sets it itself
        if (actor && selectedSlot(*player) == product->slot) GunRaiseSystem::startRaise(*player, *actor);
    }
    return ok(L::translate("debug.given", namesOf(players), product->name));
}

CommandResult clear(std::vector<Player*> const& players) {
    if (!allowed()) return fail(L::translate("debug.in_match"));
    if (players.empty()) return fail(L::translate("debug.no_player"));

    for (auto* player : players) {
        stopUsingGun(*player);
        auto hotbar = HotbarManager::getPlayerHotbar(*player);
        for (auto const& product : shopCatalog()) {
            if (isWeapon(product) && holdsProduct(hotbar.items[product.slot], product)) emptySlot(hotbar.items[product.slot]);
        }
        for (auto& item : hotbar.items) { // /give puts them into any slot
            for (auto const& gun : previewGuns())
                if (holdsProduct(item, gun)) emptySlot(item);
        }
        HotbarManager::sendHotbar(*player, hotbar);
        prop::setNative(*player, prop::kCanUseItem, false);
    }
    return ok(L::translate("debug.cleared", namesOf(players)));
}

} // namespace xbf::game::DebugWeaponCommand

// ---- command registration -------------------------------------------------------------------------------------
namespace xbf::game::DebugWeaponCommand {
// Enumerator names = product ids of ShopCatalog.cpp and previewGuns() (+ clear); kNames follows the same order.
enum class DebugWeaponParam {
    glock17,
    deagle,
    ak47,
    m4a4,
    p90,
    sg200,
    awp,
    smoke_grenade,
    flashbang,
    fragmentation,
    incendiary_grenade,
    ump45,
    mdr,
    m249,
    ssg08,
    sawed_off,
    skorpion,
    python,
    usp_s,
    clear
};
} // namespace xbf::game::DebugWeaponCommand

template <>
struct ll::command::enum_name<xbf::game::DebugWeaponCommand::DebugWeaponParam> {
    static constexpr char const* value = "xblockfire:enum.debug_weapon";
};

namespace xbf::game::DebugWeaponCommand {

// Command parameter structs need linkage (boost::pfr reflection): keep them out of the anonymous namespace.
struct DebugWeaponSelfParam {
    DebugWeaponParam weapon;
};
struct DebugWeaponOtherParam {
    DebugWeaponParam        weapon;
    CommandSelector<Player> player;
};

namespace {

constexpr char const* kNames[] = {
    "glock17", "deagle", "ak47", "m4a4", "p90", "sg200", "awp",
    "smoke_grenade", "flashbang", "fragmentation", "incendiary_grenade",
    "ump45", "mdr", "m249", "ssg08", "sawed_off", "skorpion", "python", "usp_s",
};

void execute(CommandOutput& output, std::vector<Player*> const& players, DebugWeaponParam weapon) {
    auto result = weapon == DebugWeaponParam::clear ? clear(players) : give(players, kNames[(int)weapon]);
    if (result.status == 0) output.success(result.message);
    else output.error(result.message);
}

} // namespace

void registerCommands() {
    static bool registered = false;
    if (registered) return;
    registered = true;

    auto& cmd = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "xblockfire:debug.weapon",
        "[管理員] 在比賽外取得測試武器",
        CommandPermissionLevel::GameDirectors,
        CommandFlagValue::None
    );
    cmd.overload<DebugWeaponSelfParam>().required("weapon").execute(
        [](CommandOrigin const& origin, CommandOutput& output, DebugWeaponSelfParam const& p) {
            std::vector<Player*> players;
            if (Actor* entity = origin.getEntity(); entity && entity->isPlayer())
                players.push_back(static_cast<Player*>(entity));
            execute(output, players, p.weapon);
        }
    );
    cmd.overload<DebugWeaponOtherParam>().required("weapon").required("player").execute(
        [](CommandOrigin const& origin, CommandOutput& output, DebugWeaponOtherParam const& p) {
            std::vector<Player*> players;
            for (auto* pl : p.player.results(origin)) players.push_back(pl);
            execute(output, players, p.weapon);
        }
    );
}

} // namespace xbf::game::DebugWeaponCommand
