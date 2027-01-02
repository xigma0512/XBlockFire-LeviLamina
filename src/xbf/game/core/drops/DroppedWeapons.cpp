#include "xbf/game/core/Room.h"
#include "xbf/game/core/drops/DroppedWeapons.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/InspectSystem.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/drops/DropScatter.h"
#include "xbf/game/core/drops/TouchPickup.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <unordered_map>

namespace xbf::game::DroppedWeapons {

namespace {
constexpr const char* kGunEntity   = "xblockfire:dropped_gun";
constexpr const char* kGunIndex    = "xblockfire:gun_index";
constexpr int         kPrimarySlot = 0;
constexpr int         kThrowStart  = 4; // throwable hotbar slots 4..7
constexpr int         kThrowEnd    = 7;

struct Ground {
    RoomId                   room;
    std::optional<ItemStack> gun; // set for a dropped gun entity, empty for a throwable item entity
};

std::unordered_map<ActorId, Ground> gGround;
SubscriptionId                      gAttackSub = 0;
SubscriptionId                      gTickSub   = 0;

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
bool dropGun(RoomId room, ItemStack const& gunItem, Vec3 const& pos, float yaw, std::optional<Vec3> const& spot = std::nullopt) {
    auto actor = ActorManager::getActor(gunItem);
    if (!actor) return false;
    int index = gunNumber(actor->config.id); // the range of xblockfire:gun_index in the behavior pack
    if (index == 0) return false;

    Actor* entity = spawnEntity(0, kGunEntity, pos);
    if (!entity) {
        xbf::logger().error("DroppedWeapons: failed to spawn {}", kGunEntity);
        return false;
    }
    setRotation(*entity, Vec2{0.0f, yaw}); // lies still on the ground, pointing where it fell
    setProperty(*entity, kGunIndex, index);
    gGround[actorIdOf(*entity)] = Ground{room, gunItem};
    if (spot) DropScatter::toss(*entity, *spot);
    return true;
}

// How many more of this throwable the player may carry.
int throwableRoom(Player& player, ShopProduct const& product) {
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    int  have   = typeOf(hotbar.items[product.slot]) == product.itemStackTypeId ? amountOf(hotbar.items[product.slot]) : 0;
    int total = 0;
    for (int s = kThrowStart; s <= kThrowEnd; ++s)
        if (ShopCatalogLookup::getThrowable(typeOf(hotbar.items[s]))) total += amountOf(hotbar.items[s]);
    return std::max(0, std::min(product.maxAmount - have, THROWABLE_TOTAL_LIMIT - total));
}

void raise(Player& player, GunActor const& gun, int slot) {
    if (selectedSlot(player) == slot) GunRaiseSystem::startRaise(player, gun);
    else GunAnimations::playGunRaiseAnimation(player, gun);
}

void tryPickupGun(Player& player, ActorId entityId) {
    auto it = gGround.find(entityId);
    if (it == gGround.end() || !it->second.gun) return;
    RoomId const room = it->second.room;
    if (!MemberManager::isFighting(player) || Rooms::of(player).id() != room) return;
    // a reload in progress belongs to the gun in hand: finish or cancel it first
    if (gunRuntimeState().isReloading(idOf(player))) return;

    ItemStack gunItem = *it->second.gun;
    auto      actor   = ActorManager::getActor(gunItem);
    auto      home    = GunSlotGuard::homeSlot(gunItem);
    if (!actor || !home) {
        despawn(entityId, true);
        return;
    }

    // swap: the gun in that slot must be on the ground before it is overwritten, or the pickup does not happen
    auto hotbar = HotbarManager::getPlayerHotbar(player);
    if (GunSlotGuard::homeSlot(hotbar.items[*home])) {
        if (!dropGun(room, hotbar.items[*home], location(player), rotation(player).y)) return;
    }
    despawn(entityId, false);
    hotbar.items[*home] = gunItem;
    HotbarManager::sendHotbar(player, hotbar); // also unlocks the gun for the drop key reload
    InspectSystem::clickUsed(player);

    raise(player, *actor, *home);
}

// Also one that is not in its slot at the moment: moved in the inventory screen, or on the cursor.
bool carriesPrimary(Player& player) {
    bool found = false;
    removeItems(player, [&found](ItemStack const& item, int) {
        found = found || GunSlotGuard::homeSlot(item) == kPrimarySlot;
        return false;
    });
    return found;
}

// Whoever has no primary gun takes one by walking into it. The item in hand is another one or none, so whatever the player
// does with it goes on: shooting, a reload, a grenade, planting.
void pickUpByTouch() {
    if (gGround.empty()) return;
    std::vector<Player*> players;
    for (auto* room : Rooms::all()) players.append_range(room->players());
    std::erase_if(players, [](Player* player) { return !isEmpty(getSlot(*player, kPrimarySlot)) || !TouchPickup::isAble(*player); });
    if (players.empty()) return;

    struct Touch {
        double  distance;
        Player* player;
        ActorId gun;
    };
    std::vector<Touch> touches;
    for (auto const& [id, ground] : gGround) {
        if (!ground.gun || GunSlotGuard::homeSlot(*ground.gun) != kPrimarySlot) continue;
        auto* entity = findActor(id);
        if (!entity || !isValid(entity)) continue;
        for (auto* player : players)
            if (Rooms::of(*player).id() == ground.room && TouchPickup::touches(*player, *entity))
                touches.push_back({math::distance(location(*player), location(*entity)), player, id});
    }

    // The nearest pair first: one gun for one player.
    std::ranges::sort(touches, {}, &Touch::distance);
    for (auto const& [distance, player, id] : touches) {
        auto it = gGround.find(id);
        if (it == gGround.end() || carriesPrimary(*player)) continue;
        ItemStack gun = *it->second.gun;
        despawn(id, false);
        setLockMode(gun, ItemLockMode::None);     // as in HotbarManager::sendHotbar
        setSlotAlone(*player, kPrimarySlot, gun); // they may be shooting
        if (auto actor = ActorManager::getActor(gun)) raise(*player, *actor, kPrimarySlot);
    }
}

// Vanilla touch pickup of a throwable we dropped: take what still fits into the throwable's fixed slot.
bool onPickUp(Player& player, Actor& entity) {
    auto const* stack = droppedItemOf(entity);
    if (!stack) return false;
    auto const* product = ShopCatalogLookup::getThrowable(typeOf(*stack));
    if (!product) return false; // not a throwable: vanilla behaviour
    auto it = gGround.find(actorIdOf(entity));
    if (it != gGround.end() && it->second.room != Rooms::of(player).id()) return true;
    if (!MemberManager::isFighting(player)) return true;

    int take = std::min(throwableRoom(player, *product), amountOf(*stack));
    if (take <= 0) return true;

    auto hotbar = HotbarManager::getPlayerHotbar(player);
    int  have   = typeOf(hotbar.items[product->slot]) == product->itemStackTypeId ? amountOf(hotbar.items[product->slot]) : 0;
    ItemStack item = makeItem(ItemSpec{.type = product->itemStackTypeId, .lockMode = ItemLockMode::LockInSlot});
    setAmount(item, have + take);
    hotbar.items[product->slot] = std::move(item);
    HotbarManager::sendHotbar(player, hotbar);
    if (have == 0 && selectedSlot(player) == product->slot) ItemRaise::itemChanged(player);
    Sound::playOwn("random.pop", player);

    int left = amountOf(*stack) - take;
    if (left <= 0) despawn(actorIdOf(entity), false);
    else setDroppedAmount(entity, left);
    return true;
}
} // namespace

void init() {
    gAttackSub = events::playerAttack().subscribe([](Player& player, Actor& hit) {
        auto id = actorIdOf(hit);
        if (gGround.count(id)) tryPickupGun(player, id);
    });
    gTickSub = events::tick().subscribe(pickUpByTouch);
    events::setPlayerPickUpHandler(onPickUp);
}

void shutdown() {
    clearAll();
    if (gAttackSub) events::playerAttack().unsubscribe(gAttackSub);
    if (gTickSub) events::tick().unsubscribe(gTickSub);
    gAttackSub = gTickSub = 0;
    events::setPlayerPickUpHandler({});
}

void dropOnDeath(RoomId room, Player& deadPlayer, Vec3 const& place, std::optional<Vec3> const& gunSpot, std::optional<Vec3> const& c4Spot) {
    auto hotbar = HotbarManager::getPlayerHotbar(deadPlayer);

    // one gun: the primary, else the secondary
    for (int slot : {0, 1}) {
        if (GunSlotGuard::homeSlot(hotbar.items[slot])) {
            // it lies on the ground now, and is not lost with the inventory
            if (dropGun(room, hotbar.items[slot], place, (float)(math::random() * 360 - 180), gunSpot)) clearSlot(deadPlayer, slot);
            break;
        }
    }

    // Slot and amount of each thing. Not the items themselves: to move an ItemStack inside a list takes the engine.
    std::vector<std::pair<int, int>> throwables;
    for (int slot = kThrowStart; slot <= kThrowEnd; ++slot) {
        auto const& item    = hotbar.items[slot];
        auto const* product = isEmpty(item) ? nullptr : ShopCatalogLookup::getThrowable(typeOf(item));
        if (!product) continue;
        // One by one; what is more than one can buy (the debug command) stays with the last one.
        int left = amountOf(item);
        for (int things = std::min(left, product->maxAmount); things > 0; --things) {
            int amount = things > 1 ? 1 : left;
            left -= amount;
            // the two first spots are the farthest apart, see findItemSpots()
            throwables.insert(product->maxAmount > 1 ? throwables.begin() : throwables.end(), {slot, amount});
        }
    }
    auto spots = DropScatter::findItemSpots(place, (int)throwables.size(), {gunSpot, c4Spot});
    for (std::size_t i = 0; i < throwables.size(); ++i) {
        auto [slot, amount] = throwables[i];
        ItemStack copy      = hotbar.items[slot];
        setAmount(copy, amount);
        setLockMode(copy, ItemLockMode::None);
        Actor* entity = spawnItem(0, copy, place, 10);
        if (!entity) continue;
        gGround[actorIdOf(*entity)] = Ground{room, std::nullopt};
        if (spots[i]) DropScatter::toss(*entity, *spots[i]);
    }
}

void clearAll(RoomId room) {
    std::vector<ActorId> ids;
    for (auto const& [id, ground] : gGround)
        if (ground.room == room) ids.push_back(id);
    for (auto id : ids) despawn(id, true);
    // leftovers from a crash / reload of the plugin: those of no room
    for (auto* entity : actorsOfType(0, kGunEntity))
        if (isValid(entity) && !gGround.contains(actorIdOf(*entity))) removeEntity(*entity);
}

void clearAll() {
    std::vector<ActorId> ids;
    ids.reserve(gGround.size());
    for (auto const& [id, _] : gGround) ids.push_back(id);
    for (auto id : ids) despawn(id, true);
    for (auto* entity : actorsOfType(0, kGunEntity))
        if (isValid(entity)) removeEntity(*entity);
}

} // namespace xbf::game::DroppedWeapons
