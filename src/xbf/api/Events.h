#pragma once

#include "xbf/api/Raycast.h"
#include "xbf/api/Server.h"
#include "xbf/api/Signal.h"

#include "mc/world/item/ItemStack.h"

#include <functional>
#include <string>

class Actor;
class Vec2;
class Player;

namespace xbf::events {

// world.beforeEvents.itemUse — set `cancel = true` to cancel the use.
struct ItemUse {
    Player&          player;
    ItemStack const& item;
    bool             cancel = false;
};
Signal<ItemUse&>& itemUse();

// Player chat (not commands) — set `cancel = true` to not send the vanilla message.
struct PlayerChat {
    Player&            player;
    std::string const& message;
    bool               cancel = false;
};
Signal<PlayerChat&>& playerChat();

// A PlayerAuthInputPacket has arrived: where the client looks (pitch, yaw), once per client tick. The level applies it on
// its next tick.
Signal<Player&, Vec2 const&>& authInput();

// afterEvents.itemReleaseUse / itemStopUse / itemCompleteUse (charged/food-style items).
// Order on release: itemReleaseUse -> itemStopUse. On completion: itemCompleteUse -> itemStopUse.
// `item` is a copy of the item that was being used; useDuration = remaining use ticks.
Signal<Player&, ItemStack const&, int>& itemReleaseUse();
Signal<Player&, ItemStack const&, int>& itemStopUse();
Signal<Player&, ItemStack const&, int>& itemCompleteUse();

// afterEvents.playerSpawn with initialSpawn == true (player fully joined the world).
Signal<Player&>& playerJoin();
// beforeEvents.playerLeave — the Player is still valid during the callback.
Signal<Player&>& playerLeave();

// afterEvents.entityDie for players. killer = damaging entity (may be nullptr).
Signal<Player&, Actor*>& playerDie();

// afterEvents.entityHurt — fires only when damage was actually applied.
// attacker = damaging entity (nullptr for environmental damage).
Signal<Actor&, Actor*, float>& actorHurt();

// afterEvents.entityHitEntity for player melee hits (fires even when a damage_sensor negates damage).
Signal<Player&, Actor&>& playerAttack();

// afterEvents.entitySpawn (detected at the end of the tick the actor appeared; players excluded).
Signal<Actor&>& actorSpawn();
// beforeEvents.entityRemove equivalent: actor id + type id after it disappeared from the world.
Signal<ActorId, std::string const&>& actorRemoved();

// afterEvents.playerHotbarSelectedSlotChange (previousSlot, newSlot).
Signal<Player&, int, int>& hotbarSlotChange();

// Change of a watched data-driven actor property on a player (value rendered as string:
// enum -> its value, bool -> "true"/"false", numbers -> std::to_string). See watchPlayerProperty().
Signal<Player&, std::string const&, std::string const&, std::string const&>& playerPropertyChange();
void watchPlayerProperty(std::string const& name);

// Runs every server tick after the Scheduler has run its tasks.
Signal<>& tick();
// afterEvents.worldLoad — fired once when the plugin is enabled and the level exists.
Signal<>& worldLoad();

// projectileHitBlock for projectiles. Return true when handled: the vanilla on-hit behaviour
// (e.g. stick_in_ground) is then skipped for this hit. hitVector = projectile velocity at impact.
using ProjectileHitBlockHandler = std::function<bool(Actor& projectile, BlockHit const& hit, Vec3 const& hitVector)>;
void setProjectileHitBlockHandler(ProjectileHitBlockHandler handler);

// Player::drop (drop key, dragging out of the inventory screen, ...). Return true to cancel: nothing is spawned.
// The item has usually already left the player's container by then; the handler must give it back if it wants.
using PlayerDropHandler = std::function<bool(Player& player, ItemStack const& item)>;
void setPlayerDropHandler(PlayerDropHandler handler);

// Runs `fn` right after the client packet being handled now (inventory transaction, item stack request, player
// action or auth input) has been fully applied, i.e. still before entities tick; at the latest on the next tick.
void runAfterPacket(std::function<void()> fn);

// Vanilla touch pickup of an item entity (Player::take). Return true to cancel: the entity stays where it is (the
// handler may change its stack or remove it itself).
using PlayerPickUpHandler = std::function<bool(Player& player, Actor& itemEntity)>;
void setPlayerPickUpHandler(PlayerPickUpHandler handler);

// A player hits another actor with the left button. `hitPos` is the point the client saw itself hit. Return true to end it
// here: no damage, no playerAttack().
using ActorHitHandler = std::function<bool(Player& player, Actor& target, Vec3 const& hitPos)>;
void setActorHitHandler(ActorHitHandler handler);

// Runs `fn` on the thread that ticks the level and returns when it is done. LeviLamina disables mods on another thread
// while the level may still be ticking.
void runOnTickThread(std::function<void()> fn);

// Internal lifecycle.
void flushAfterPacket();
void install();
void stopTicking(); // tick() and everything polled every tick; call on the tick thread
void uninstall();

} // namespace xbf::events
