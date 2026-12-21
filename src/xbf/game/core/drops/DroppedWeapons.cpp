#include "xbf/game/core/drops/DroppedWeapons.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/util/ItemStackFactory.h"
#include "xbf/game/util/Property.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/item/ItemActor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <unordered_map>

namespace xbf::game::DroppedWeapons {

namespace {
constexpr const char* kGunEntity   = "xblockfire:dropped_gun";
constexpr const char* kGunIndex    = "xblockfire:gun_index";
constexpr const char* kItemEntity  = "minecraft:item";
constexpr int         kThrowStart  = 4; // throwable hotbar slots 4..7
constexpr int         kThrowEnd    = 7;
constexpr int         kSweepPeriod = 10;

// Same order as packs/resource_pack/render_controllers/xbf_dropped_gun.render_controllers.json (index 1..7).
constexpr std::array<std::string_view, 7> kGunOrder{"glock17", "deagle", "ak47", "m4a4", "awp", "p90", "sg200"};

struct Ground {
    std::optional<ItemStack> gun;    // set for a dropped gun entity, empty for a throwable item entity
    std::uint64_t            expire; // 0 = never
};

std::unordered_map<ActorId, Ground> gGround;
SubscriptionId                      gAttackSub = 0;
TaskId                              gSweepTask = kNoTask;

bool isPlaying(Player& player) {
    if (!MemberManager::includePlayer(player) || !prop::isAlive(player).value_or(false)) return false;
    auto team = MemberManager::getPlayerTeam(player);
    return team == TeamEnum::Attacker || team == TeamEnum::Defender;
}

std::uint64_t expiryFor(std::optional<int> despawnTicks) {
    return despawnTicks ? scheduler().currentTick() + static_cast<std::uint64_t>(std::max(1, *despawnTicks)) : 0;
}

void forget(ActorId id, bool removeActor) {
    auto it = gGround.find(id);
    if (it == gGround.end()) return;
    if (removeActor && it->second.gun) {
        if (auto actor = ActorManager::getActor(*it->second.gun)) ActorManager::removeActor(actor->uuid);
    }
    gGround.erase(it);
}

void despawn(ActorId id, bool removeActor) {
    if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
    forget(id, removeActor);
}

// false when nothing could be put on the ground
bool dropGun(ItemStack const& gunItem, Vec3 const& pos, float yaw, std::optional<int> despawnTicks) {
    auto actor = ActorManager::getActor(gunItem);
    if (!actor) return false;
    int index = 0;
    for (int i = 0; i < (int)kGunOrder.size(); ++i)
        if (kGunOrder[i] == actor->typeId) index = i + 1;
    if (index == 0) return false;

    Actor* entity = spawnEntity(0, kGunEntity, pos);
    if (!entity) {
        xbf::logger().error("DroppedWeapons: failed to spawn {}", kGunEntity);
        return false;
    }
    setRotation(*entity, Vec2{0.0f, yaw}); // lies still on the ground, pointing where it fell
    setProperty(*entity, kGunIndex, index);
    gGround[actorIdOf(*entity)] = Ground{gunItem, expiryFor(despawnTicks)};
    return true;
}

ShopProduct const* throwableProduct(std::string const& type) {
    for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable))
        if (product->itemStackTypeId == type) return product;
    return nullptr;
}

// How many more of this throwable the player may carry.
int throwableRoom(Player& player, ShopProduct const& product) {
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    int  have   = typeOf(hotbar.items[product.slot]) == product.itemStackTypeId ? amountOf(hotbar.items[product.slot]) : 0;
    if (gameroom().gameMode() == GameModeEnum::Deathmatch) return std::max(0, 1 - have); // restock keeps 1 per type
    int total = 0;
    for (int s = kThrowStart; s <= kThrowEnd; ++s)
        if (throwableProduct(typeOf(hotbar.items[s]))) total += amountOf(hotbar.items[s]);
    return std::max(0, std::min(product.maxAmount - have, THROWABLE_TOTAL_LIMIT - total));
}

void tryPickupGun(Player& player, ActorId entityId) {
    auto it = gGround.find(entityId);
    if (it == gGround.end() || !it->second.gun) return;
    if (!isPlaying(player)) return;
    // a reload in progress belongs to the gun in hand: finish or cancel it first
    if (prop::nativeString(player, prop::kStateReload) == GunReloadState::Reloading) return;

    ItemStack gunItem = *it->second.gun;
    auto      actor   = ActorManager::getActor(gunItem);
    auto      home    = GunSlotGuard::homeSlot(gunItem);
    if (!actor || !home) {
        despawn(entityId, true);
        return;
    }
    std::uint64_t expire = it->second.expire;

    // swap: the gun in that slot must be on the ground before it is overwritten, or the pickup does not happen
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    if (GunSlotGuard::homeSlot(hotbar.items[*home])) {
        std::optional<int> ttl;
        if (expire) ttl = static_cast<int>(expire > scheduler().currentTick() ? expire - scheduler().currentTick() : 1);
        if (!dropGun(hotbar.items[*home], location(player), rotation(player).y, ttl)) return;
    }
    despawn(entityId, false);
    hotbar.items[*home] = gunItem;
    HotbarManager::sendHotbar(player, hotbar); // also unlocks the gun for the drop key reload

    if (selectedSlot(player) == *home) GunRaiseSystem::startRaise(player, *actor);
    else GunAnimations::playGunRaiseAnimation(player, *actor);
}

// Vanilla touch pickup of a throwable we dropped: take what still fits into the throwable's fixed slot.
bool onPickUp(Player& player, Actor& entity) {
    auto const* stack = droppedItemOf(entity);
    if (!stack) return false;
    auto const* product = throwableProduct(typeOf(*stack));
    if (!product) return false; // not a throwable: vanilla behaviour
    if (!isPlaying(player)) return true;

    int take = std::min(throwableRoom(player, *product), amountOf(*stack));
    if (take <= 0) return true;

    auto hotbar = HotbarManager::getPlayerHotbar(player);
    int  have   = typeOf(hotbar.items[product->slot]) == product->itemStackTypeId ? amountOf(hotbar.items[product->slot]) : 0;
    ItemStack item = ItemStackFactory::create(ItemStackInfo{.type = product->itemStackTypeId, .lockMode = ItemLockMode::LockInSlot});
    setAmount(item, have + take);
    hotbar.items[product->slot] = std::move(item);
    HotbarManager::sendHotbar(player, hotbar);
    playSound(player, "random.pop");

    int left = amountOf(*stack) - take;
    if (left <= 0) despawn(actorIdOf(entity), false);
    else setAmount(static_cast<::ItemActor&>(entity).item(), left);
    return true;
}

// Despawns expired drops. An entity that cannot be found may just sit in an unloaded chunk, so its record (and the
// gun's ItemActor) is kept: it is still pickable when the chunk loads again, and clearAll() removes it at the latest.
void sweep() {
    auto now = scheduler().currentTick();
    std::vector<ActorId> expired;
    for (auto const& [id, ground] : gGround) {
        if (!ground.expire || now < ground.expire) continue;
        auto* entity = findActor(id);
        if (entity && isValid(entity)) expired.push_back(id);
    }
    for (auto id : expired) despawn(id, true);
}
} // namespace

void init() {
    gAttackSub = events::playerAttack().subscribe([](Player& player, Actor& hit) {
        auto id = actorIdOf(hit);
        if (gGround.count(id)) tryPickupGun(player, id);
    });
    events::setPlayerPickUpHandler(onPickUp);
    gSweepTask = scheduler().runInterval(sweep, kSweepPeriod);
}

void shutdown() {
    clearAll();
    if (gAttackSub) events::playerAttack().unsubscribe(gAttackSub);
    gAttackSub = 0;
    events::setPlayerPickUpHandler({});
    if (gSweepTask != kNoTask) scheduler().clearRun(gSweepTask);
    gSweepTask = kNoTask;
}

void dropOnDeath(Player& deadPlayer, std::optional<int> despawnTicks) {
    auto hotbar = HotbarManager::getPlayerHotbar(deadPlayer);
    Vec3 pos    = location(deadPlayer);

    // one gun: the primary, else the secondary
    for (int slot : {0, 1}) {
        if (GunSlotGuard::homeSlot(hotbar.items[slot])) {
            dropGun(hotbar.items[slot], pos, rotation(deadPlayer).y, despawnTicks);
            break;
        }
    }

    for (int slot = kThrowStart; slot <= kThrowEnd; ++slot) {
        auto const& item = hotbar.items[slot];
        if (isEmpty(item) || !throwableProduct(typeOf(item))) continue;
        ItemStack copy = item;
        setLockMode(copy, ItemLockMode::None);
        if (Actor* entity = spawnItem(0, copy, pos, 10)) gGround[actorIdOf(*entity)] = Ground{std::nullopt, expiryFor(despawnTicks)};
    }
}

void clearAll() {
    std::vector<ActorId> ids;
    ids.reserve(gGround.size());
    for (auto const& [id, _] : gGround) ids.push_back(id);
    for (auto id : ids) despawn(id, true);
    // leftovers from a crash / reload of the plugin
    for (auto* entity : actorsOfType(0, kGunEntity))
        if (isValid(entity)) removeEntity(*entity);
}

} // namespace xbf::game::DroppedWeapons
