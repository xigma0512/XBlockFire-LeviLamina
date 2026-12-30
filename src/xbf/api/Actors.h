#pragma once

#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/phys/AABB.h"

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

class Actor;
class Player;
class ItemStack;

namespace xbf {

// ---- identity / basic state -------------------------------------------------
[[nodiscard]] std::string typeIdOf(Actor const& actor); // e.g. "minecraft:player", "xblockfire:fragmentation"
[[nodiscard]] Player*     asPlayer(Actor* actor);
[[nodiscard]] bool        isValid(Actor const* actor); // alive in world, not removed
[[nodiscard]] int         dimensionOf(Actor const& actor);
[[nodiscard]] Vec3        location(Actor const& actor);     // feet position (Script entity.location)
[[nodiscard]] Vec3        headLocation(Actor const& actor); // eye position (Script getHeadLocation)
[[nodiscard]] Vec3        viewDirection(Actor const& actor);
[[nodiscard]] Vec2        rotation(Actor const& actor); // x = pitch, y = yaw (degrees)
void                      setRotation(Actor& actor, Vec2 const& rot);
Vec3 velocity(Actor const& actor);
void                      setVelocity(Actor& actor, Vec3 const& v); // blocks / tick
// Also for players, whose client moves them: it goes on with what it has pressed since.
void                      addPlayerVelocity(Player& player, Vec3 const& change);
[[nodiscard]] bool        isSneaking(Actor const& actor);
[[nodiscard]] bool        isOnGround(Actor const& actor);
[[nodiscard]] AABB        hitbox(Actor const& actor);
// The player who shot or threw this projectile, when the game knows.
[[nodiscard]] std::optional<PlayerId> playerOwnerOf(Actor const& projectile);
void                      teleport(Actor& actor, Vec3 const& pos); // keeps the dimension and the rotation
void                      teleport(Actor& actor, Vec3 const& pos, Vec2 const& rot);

// The name shown above a player, empty: none. Not the name by which the plugin knows the player (nameOf()).
[[nodiscard]] std::string nameTagOf(Player const& player);
void                      setNameTag(Player& player, std::string const& name); // everybody is told

bool addTag(Actor& actor, std::string const& tag);
bool removeTag(Actor& actor, std::string const& tag);

// Item carried by a dropped item entity (minecraft:item), nullptr otherwise.
[[nodiscard]] ItemStack const* droppedItemOf(Actor const& actor);
void                           setDroppedAmount(Actor& itemEntity, int amount); // only for such an entity

// ---- spawning / removal -----------------------------------------------------
Actor* spawnEntity(int dimId, std::string const& type, Vec3 const& pos);
// A vanilla item entity holding `item`; players can touch-pick it up after `pickupDelay` ticks.
Actor* spawnItem(int dimId, ItemStack const& item, Vec3 const& pos, int pickupDelay = 10);
// Script entity.remove(): despawn immediately.
void removeEntity(Actor& actor);

// ---- queries ---------------------------------------------------------------
// All actors of a type id in the given dimension (type empty = any).
std::vector<Actor*> actorsOfType(int dimId, std::string const& type);

// ---- native (data-driven) actor properties ----------------------------------
using PropertyValue = std::variant<int, float, bool, std::string>;
[[nodiscard]] std::optional<PropertyValue> getProperty(Actor const& actor, std::string_view name);
[[nodiscard]] std::optional<std::string>   getPropertyString(Actor const& actor, std::string_view name); // enum props
[[nodiscard]] std::optional<int>           getPropertyInt(Actor const& actor, std::string_view name);
[[nodiscard]] std::optional<bool>          getPropertyBool(Actor const& actor, std::string_view name);
// Queues the value like Script setProperty (applied end of tick, synced to clients).
bool setProperty(Actor& actor, std::string_view name, PropertyValue const& value);
// An int property, without waiting for the end of the tick: it has the value from here on and the player's own client is told
// at once. All other clients get it as after setProperty().
bool setPropertyNow(Player& player, std::string_view name, int value);

// ---- alive in the current round (kept here, not on the entity; forgotten when the player leaves) ----
void                setAliveFlag(PlayerId id, bool alive);
std::optional<bool> aliveFlag(PlayerId id); // nullopt: never set
void                clearAliveFlag(PlayerId id);
void                clearAliveFlags();

// ---- health / damage ---------------------------------------------------------
// Not on the death screen. Whether a player is alive in the current round is something else: aliveFlag().
[[nodiscard]] bool  hasLivingBody(Player const& player);
[[nodiscard]] float currentHealth(Actor const& actor);
[[nodiscard]] float maxHealth(Actor const& actor);
void                setHealth(Actor& actor, float value);
void                resetHealthToMax(Actor& actor); // health component resetToMaxValue()
// With the cause "override". Returns true if damage was applied.
bool                applyDamage(Actor& target, float amount);

// ---- movement speed attribute (Script getComponent('movement')) --------------
// The speed effects like slowness are applied to, and which returns when they end. Does nothing when it is set already.
void setMovementSpeed(Actor& actor, float value);

// ---- effects ----------------------------------------------------------------
void addSlowness(Actor& actor, int durationTicks); // level 1, without particles

// ---- player only -------------------------------------------------------------
enum class GameMode { Survival = 0, Creative = 1, Adventure = 2, Spectator = 6 };
[[nodiscard]] GameMode gameModeOf(Player const& player);
void                   setGameMode(Player& player, GameMode mode);
// Hovers where it is, also in adventure mode; false also takes the ability to fly. Not for spectators, who always fly.
void                   setHovering(Player& player, bool hovering);
// Gives back the abilities a development version of 1.0.3 took away during a match (tags, saved with the player).
void                   restoreBlockUse(Player& player);
// XP
void              resetLevel(Player& player);
void              addExperience(Player& player, int xp);
[[nodiscard]] int levelOf(Player const& player);
[[nodiscard]] int totalXp(Player& player);
// Food bar (0..20) and saturation; clears the exhaustion. Does nothing when the player already has these values.
void setFood(Player& player, float hunger, float saturation);
// inputpermission set <player> movement|lateral_movement|camera|... enabled|disabled
// Commands do not reach a dead player: then after the respawn, with the last value set until then.
void setInputPermission(Player& player, std::string const& permission, bool enabled);
void forgetWaitingPermissions(); // when the scheduler stops

} // namespace xbf
