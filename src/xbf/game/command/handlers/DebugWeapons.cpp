#include "xbf/game/player/MemberManager.h"
#include "xbf/game/command/handlers/DebugWeapons.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"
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

namespace {

constexpr int GRENADES = 16; // a full stack (max_stack_size of the items)

Subs gSubs;

// The gun in hand is about to be replaced: end what it was doing.
void stopUsingGun(Player& player) {
    PlayerId id = idOf(player);
    gunRuntimeState().stopFiring(id);
    gunRuntimeState().clearPendingReleaseFire(id);
    GunReloadSystem::cancel(player);
}

void emptySlot(ItemStack& slot) {
    if (auto actor = ActorManager::getActor(slot)) ActorManager::removeActor(actor->uuid);
    slot = ItemStack{};
}

bool isWeapon(ShopProduct const& product) { return product.category != ShopCategoryId::Armor; }

ShopProduct const* findWeapon(std::string const& productId) {
    auto const* product = ShopCatalogLookup::getProduct(productId);
    return product && isWeapon(*product) ? product : nullptr;
}

// Is this one of the items give() hands out for that slot (not something the player put there)?
bool holdsProduct(ItemStack const& item, ShopProduct const& product) {
    if (isEmpty(item)) return false;
    if (auto actor = ActorManager::getActor(item)) return actor->config.id == product.productId;
    return !product.itemStackTypeId.empty() && typeOf(item) == product.itemStackTypeId;
}

std::string namesOf(std::vector<Player*> const& players) {
    std::string names;
    for (auto* p : players) names += (names.empty() ? "" : ", ") + nameOf(*p);
    return names;
}

// The behavior pack takes one away with every throw. Filled up long before the stack is empty, but not every time: each
// change of the item in hand is sent to the client, which may already be pulling the next one.
void refillGrenades(PlayerId const& id, int slot, std::string const& type) {
    auto* player = findPlayer(id);
    if (!player || !allowed(*player)) return;
    ItemStack item = getSlot(*player, slot);
    if (typeOf(item) != type || amountOf(item) >= GRENADES / 2) return; // or taken back in the meantime
    setAmount(item, GRENADES);
    setSlotAlone(*player, slot, item);
}

} // namespace

void init() {
    gSubs.add(events::itemStopUse(), [](Player& player, ItemStack const& item, int) {
        if (!allowed(player) || !ShopCatalogLookup::getThrowable(typeOf(item))) return;
        // not in the event: the engine is still busy with the item
        scheduler().run([id = idOf(player), slot = selectedSlot(player), type = typeOf(item)] { refillGrenades(id, slot, type); });
    });
}

void shutdown() { gSubs.clear(); }

// While a transition runs the old (idle) phase is still current, but the match is already handing out its hotbars.
bool allowed(Player const& player) {
    auto& room = Rooms::of(player);
    return room.id() != kLobbyRoom && room.phases().inLobby() && !room.phases().isPhaseTransitioning();
}

CommandResult give(std::vector<Player*> const& players, std::string const& productId) {
    if (!std::ranges::all_of(players, [](Player* p) { return allowed(*p); })) return CommandResult::fail(L::translate("debug.in_match"));
    if (players.empty()) return CommandResult::fail(L::translate("debug.no_player"));
    auto const* product = findWeapon(productId);
    if (!product) return CommandResult::fail(L::translate("shop.error.product_not_found"));

    for (auto* player : players) {
        stopUsingGun(*player);

        auto  hotbar = HotbarManager::getPlayerHotbar(*player);
        auto& slot   = hotbar.items[product->slot];
        emptySlot(slot);
        slot = LoadoutManager::createProductItem(*product, MemberManager::roomOf(*player));
        setAmount(slot, product->category == ShopCategoryId::Throwable ? GRENADES : product->maxAmount);
        auto actor = ActorManager::getActor(slot);
        HotbarManager::sendHotbar(*player, hotbar);

        prop::setNative(*player, prop::kCanUseItem, true); // off outside a match; every match start sets it itself
        if (actor && selectedSlot(*player) == product->slot) GunRaiseSystem::startRaise(*player, *actor);
    }
    return CommandResult::ok(L::translate("debug.given", namesOf(players), product->name));
}

CommandResult clear(std::vector<Player*> const& players) {
    if (!std::ranges::all_of(players, [](Player* p) { return allowed(*p); })) return CommandResult::fail(L::translate("debug.in_match"));
    if (players.empty()) return CommandResult::fail(L::translate("debug.no_player"));

    for (auto* player : players) {
        stopUsingGun(*player);
        auto hotbar = HotbarManager::getPlayerHotbar(*player);
        for (auto const& product : shopCatalog()) {
            if (isWeapon(product) && holdsProduct(hotbar.items[product.slot], product)) emptySlot(hotbar.items[product.slot]);
        }
        HotbarManager::sendHotbar(*player, hotbar);
        prop::setNative(*player, prop::kCanUseItem, false);
    }
    return CommandResult::ok(L::translate("debug.cleared", namesOf(players)));
}

} // namespace xbf::game::DebugWeaponCommand

// ---- command registration -------------------------------------------------------------------------------------
namespace xbf::game::DebugWeaponCommand {
// Enumerator names = product ids of ShopCatalog.cpp (+ clear); kNames follows the same order.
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
    "ump45", "mdr", "m249", "ssg08", "sawed_off", "skorpion", "usp_s",
};

void execute(CommandOutput& output, std::vector<Player*> const& players, DebugWeaponParam weapon) {
    report(output, weapon == DebugWeaponParam::clear ? clear(players) : give(players, kNames[(int)weapon]));
}

} // namespace

void registerCommands() {
    auto& cmd = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "xblockfire:debug.weapon",
        "[管理員] 在比賽外取得測試武器",
        CommandPermissionLevel::GameDirectors,
        CommandFlagValue::None
    );
    cmd.overload<DebugWeaponSelfParam>().required("weapon").execute(
        [](CommandOrigin const& origin, CommandOutput& output, DebugWeaponSelfParam const& p) {
            std::vector<Player*> players;
            if (auto* player = asPlayer(origin.getEntity())) players.push_back(player);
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
