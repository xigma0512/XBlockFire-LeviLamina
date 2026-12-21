#pragma once

#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockPos.h"

#include <optional>
#include <string>
#include <variant>
#include <vector>

class Actor;
class Player;
class ItemStack;

namespace xbf {

// ---- identity / basic state -------------------------------------------------
[[nodiscard]] std::string typeIdOf(Actor const& actor); // e.g. "minecraft:player", "xblockfire:fragmentation"
[[nodiscard]] bool        isPlayer(Actor const& actor);
[[nodiscard]] Player*     asPlayer(Actor* actor);
[[nodiscard]] bool        isValid(Actor const* actor); // alive in world, not removed
[[nodiscard]] int         dimensionOf(Actor const& actor);
[[nodiscard]] Vec3        location(Actor const& actor);     // feet position (Script entity.location)
[[nodiscard]] Vec3        headLocation(Actor const& actor); // eye position (Script getHeadLocation)
[[nodiscard]] Vec3        viewDirection(Actor const& actor);
[[nodiscard]] Vec2        rotation(Actor const& actor); // x = pitch, y = yaw (degrees)
void                      setRotation(Actor& actor, Vec2 const& rot);
[[nodiscard]] Vec3        velocity(Actor const& actor); // blocks / tick
void                      setVelocity(Actor& actor, Vec3 const& v);
[[nodiscard]] bool        isSneaking(Actor const& actor);
[[nodiscard]] bool        isOnGround(Actor const& actor);
// Script semantics: teleport to location keeping dimension (rotation unchanged unless given).
void teleport(Actor& actor, Vec3 const& pos);
void teleport(Actor& actor, Vec3 const& pos, Vec2 const& rot);

[[nodiscard]] std::string nameTagOf(Actor const& actor);
void                      setNameTag(Actor& actor, std::string const& name);

bool               addTag(Actor& actor, std::string const& tag);
bool               removeTag(Actor& actor, std::string const& tag);
[[nodiscard]] bool hasTag(Actor const& actor, std::string const& tag);

// Item carried by a dropped item entity (minecraft:item), nullptr otherwise.
[[nodiscard]] ItemStack const* droppedItemOf(Actor const& actor);

// ---- spawning / removal -----------------------------------------------------
Actor* spawnEntity(int dimId, std::string const& type, Vec3 const& pos);
// A vanilla item entity holding `item`; players can touch-pick it up after `pickupDelay` ticks.
Actor* spawnItem(int dimId, ItemStack const& item, Vec3 const& pos, int pickupDelay = 10);
// Script entity.remove(): despawn immediately.
void removeEntity(Actor& actor);

// ---- queries ---------------------------------------------------------------
// All actors of a type id in the given dimension (type empty = any).
std::vector<Actor*> actorsOfType(int dimId, std::string const& type);
// Script dimension.getEntities({location, maxDistance, type}).
std::vector<Actor*> actorsNear(int dimId, Vec3 const& center, float maxDistance, std::string const& type = {});

// ---- native (data-driven) actor properties ----------------------------------
using PropertyValue = std::variant<int, float, bool, std::string>;
[[nodiscard]] std::optional<PropertyValue> getProperty(Actor const& actor, std::string const& name);
[[nodiscard]] std::optional<std::string>   getPropertyString(Actor const& actor, std::string const& name); // enum props
[[nodiscard]] std::optional<int>           getPropertyInt(Actor const& actor, std::string const& name);
[[nodiscard]] std::optional<bool>          getPropertyBool(Actor const& actor, std::string const& name);
// Queues the value like Script setProperty (applied end of tick, synced to clients).
bool setProperty(Actor& actor, std::string const& name, PropertyValue const& value);

// ---- in-memory dynamic properties (Script set/getDynamicProperty) -----------
using DynamicValue = std::variant<bool, double, std::string>;
void                        setDynamic(ActorId id, std::string const& key, std::optional<DynamicValue> value);
std::optional<DynamicValue> getDynamic(ActorId id, std::string const& key);
bool                        getDynamicBool(ActorId id, std::string const& key, bool fallback = false);
void                        clearDynamic(ActorId id);

// ---- health / damage ---------------------------------------------------------
[[nodiscard]] float currentHealth(Actor const& actor);
[[nodiscard]] float maxHealth(Actor const& actor);
void                setHealth(Actor& actor, float value);
void                resetHealthToMax(Actor& actor); // health component resetToMaxValue()
enum class DamageCause { Override, EntityAttack, Projectile, EntityExplosion, Fire };
// Script applyDamage(amount, {cause, damagingEntity}). Returns true if damage was applied.
bool applyDamage(Actor& target, float amount, DamageCause cause = DamageCause::Override, Actor* attacker = nullptr);
void kill(Actor& actor);

// ---- movement speed attribute (Script getComponent('movement')) --------------
[[nodiscard]] float movementSpeed(Actor const& actor);
[[nodiscard]] float defaultMovementSpeed(Actor const& actor);
void                setMovementSpeed(Actor& actor, float value);

// ---- effects ----------------------------------------------------------------
// name: Script effect id without namespace ("slowness", "regeneration", "saturation", "blindness", ...).
void addEffect(Actor& actor, std::string const& name, int durationTicks, int amplifier = 0, bool showParticles = true);
void removeEffect(Actor& actor, std::string const& name);
void clearEffects(Actor& actor);

// ---- player only -------------------------------------------------------------
enum class GameMode { Survival = 0, Creative = 1, Adventure = 2, Spectator = 6 };
void                   setGameMode(Player& player, GameMode mode);
[[nodiscard]] GameMode gameModeOf(Player const& player);
// XP (Script player.resetLevel / addLevels / addExperience / level / getTotalXp).
void              resetLevel(Player& player);
void              addLevels(Player& player, int levels);
void              addExperience(Player& player, int xp);
[[nodiscard]] int levelOf(Player const& player);
[[nodiscard]] int totalXp(Player& player);
// Food bar (0..20) and saturation; clears the exhaustion. Does nothing when the player already has these values.
void setFood(Player& player, float hunger, float saturation);
[[nodiscard]] float hungerOf(Player const& player);
// inputpermission set <player> movement|lateral_movement|camera|... enabled|disabled
void setInputPermission(Player& player, std::string const& permission, bool enabled);

} // namespace xbf
