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

// A player starts to use an item — set `cancel = true` to cancel the use.
struct ItemUse {
    Player&          player;
    ItemStack const& item;
    bool             cancel = false;
};
Signal<ItemUse&>& itemUse();

// The use button of a player's client, whatever it points at: the air, a block or an actor. Comes after itemUse, also when that
// was cancelled, and again and again while the button is held. The client says nothing while the hand is empty.
Signal<Player&>& useButton();

// A player uses a block that reacts to it (door, button, chest, crafting table, item frame, ...) — set `cancel = true` to
// prevent it. Carts, boats and animals with a chest are not covered: closeContainer().
struct BlockUse {
    Player& player;
    bool    cancel = false;
};
Signal<BlockUse&>& blockUse();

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

// The player jumps off the ground, as the client says.
Signal<Player&>& playerJump();

// Charged / food-style items.
// Order on release: itemReleaseUse -> itemStopUse. On completion: itemCompleteUse -> itemStopUse.
// `item` is a copy of the item that was being used; useDuration = remaining use ticks.
Signal<Player&, ItemStack const&, int>& itemReleaseUse();
Signal<Player&, ItemStack const&, int>& itemStopUse();
Signal<Player&, ItemStack const&, int>& itemCompleteUse();

// The player has fully joined the world.
Signal<Player&>& playerJoin();
// The Player is still valid during the callback.
Signal<Player&>& playerLeave();

// killer = damaging entity (may be nullptr).
Signal<Player&, Actor*>& playerDie();

// Player melee hits (fires even when a damage_sensor negates damage).
Signal<Player&, Actor&>& playerAttack();

// The attack button of a living player's client: on nothing, on a block or on an actor (then playerAttack comes as well, before
// or after it). May come more than once for one press, and goes on while it is held on a block. Not for using, building or
// dropping an item, which swing the arm too.
Signal<Player&>& leftClick();

// Detected at the end of the tick the actor appeared; players excluded.
Signal<Actor&>& actorSpawn();
// Actor id + type id, after it disappeared from the world.
Signal<ActorId, std::string const&>& actorRemoved();

// Selected hotbar slot: previousSlot, newSlot.
// Comes with the next level tick. Also when the player went to another slot and back within one tick: both are the same then.
Signal<Player&, int, int>& hotbarSlotChange();
// The player has selected another slot, but hotbarSlotChange is still to come.
bool slotChangePending(Player& player);

// Change of a watched data-driven actor property on a player (value rendered as string:
// enum -> its value, bool -> "true"/"false", numbers -> std::to_string). See watchPlayerProperty().
Signal<Player&, std::string const&, std::string const&, std::string const&>& playerPropertyChange();
void watchPlayerProperty(std::string const& name);

// Runs every server tick after the Scheduler has run its tasks.
Signal<>& tick();
// Fired once when the plugin is enabled and the level exists.
Signal<>& worldLoad();

// projectileHitBlock for projectiles. Return true when handled: the vanilla on-hit behaviour
// (e.g. stick_in_ground) is then skipped for this hit. hitVector = projectile velocity at impact.
using ProjectileHitBlockHandler = std::function<bool(Actor& projectile, BlockHit const& hit, Vec3 const& hitVector)>;
void setProjectileHitBlockHandler(ProjectileHitBlockHandler handler);

// Player::drop (drop key, dragging out of the inventory screen, ...). Return true to cancel: nothing is spawned.
// The item has usually already left the player's container by then; the handler must give it back if it wants.
using PlayerDropHandler = std::function<bool(Player& player, ItemStack const& item)>;
void setPlayerDropHandler(PlayerDropHandler handler);

// Return true for a player whose hits and swings in the air do nothing: not even the sound that others hear.
using PlayerSwingHandler = std::function<bool(Player& player)>;
void setPlayerSwingHandler(PlayerSwingHandler handler);

// Runs `fn` right after the client packet being handled now (inventory transaction, item stack request, player
// action or auth input) has been fully applied, i.e. still before entities tick; at the latest on the next tick.
void runAfterPacket(std::function<void()> fn);

// Vanilla touch pickup of an item entity (Player::take). Return true to cancel: the entity stays where it is (the
// handler may change its stack or remove it itself).
using PlayerPickUpHandler = std::function<bool(Player& player, Actor& itemEntity)>;
void setPlayerPickUpHandler(PlayerPickUpHandler handler);

// Runs `fn` on the thread that ticks the level and returns when it is done. LeviLamina disables mods on another thread
// while the level may still be ticking.
void runOnTickThread(std::function<void()> fn);

// Internal lifecycle.
void flushAfterPacket();
void install();
void stopTicking(); // tick() and everything polled every tick, and forgets what it knew; call on the tick thread
void uninstall();   // after stopTicking()

} // namespace xbf::events
