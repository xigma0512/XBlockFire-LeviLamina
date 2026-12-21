#include "xbf/api/Actors.h"

#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/deps/shared_types/legacy/actor/ActorDamageCause.h"
#include "mc/server/commands/CommandUtils.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDefinitionIdentifier.h"
#include "mc/world/actor/item/ItemActor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/state/ActorPropertyUtils.h"
#include "mc/world/actor/state/PropertyComponent.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/attribute/BaseAttributeMap.h"
#include "mc/world/attribute/SharedAttributes.h"
#include "mc/world/effect/EffectDuration.h"
#include "mc/world/effect/MobEffectInstance.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/GameType.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Spawner.h"
#include "mc/world/phys/AABB.h"

#include <format>
#include <unordered_map>

namespace xbf {

std::string typeIdOf(Actor const& actor) { return actor.getTypeName(); }
bool        isPlayer(Actor const& actor) { return actor.isPlayer(); }
Player*     asPlayer(Actor* actor) { return (actor && actor->isPlayer()) ? static_cast<Player*>(actor) : nullptr; }
bool        isValid(Actor const* actor) { return actor && !static_cast<bool>(actor->mRemoved) && actor->isInWorld(); }
int         dimensionOf(Actor const& actor) { return (int)actor.getDimensionId(); }
Vec3        location(Actor const& actor) { return actor.getFeetPos(); }
Vec3        headLocation(Actor const& actor) { return actor.getHeadPos(); }
Vec3        viewDirection(Actor const& actor) { return actor.getViewVector(1.0f); }
Vec2        rotation(Actor const& actor) { return actor.getRotation(); }
void        setRotation(Actor& actor, Vec2 const& rot) { const_cast<Vec2&>(actor.getRotation()) = rot; }
Vec3        velocity(Actor const& actor) { return actor.getPosDelta(); }

void setVelocity(Actor& actor, Vec3 const& v) {
    const_cast<Vec3&>(actor.getPosDelta()) = v;
    actor.sendMotionPacketIfNeeded();
}

bool isSneaking(Actor const& actor) { return actor.isSneaking(); }
bool isOnGround(Actor const& actor) { return actor.isOnGround(); }

void teleport(Actor& actor, Vec3 const& pos) { actor.teleport(pos, actor.getDimensionId()); }
void teleport(Actor& actor, Vec3 const& pos, Vec2 const& rot) { actor.teleport(pos, actor.getDimensionId(), rot); }

std::string nameTagOf(Actor const& actor) { return actor.getNameTag(); }
void        setNameTag(Actor& actor, std::string const& name) { actor.setNameTag(name); }

bool addTag(Actor& actor, std::string const& tag) { return actor.addTag(tag); }
bool removeTag(Actor& actor, std::string const& tag) { return actor.removeTag(tag); }
bool hasTag(Actor const& actor, std::string const& tag) { return actor.hasTag(tag); }

ItemStack const* droppedItemOf(Actor const& actor) {
    if (!actor.isType(ActorType::ItemEntity)) return nullptr;
    return &static_cast<ItemActor const&>(actor).item();
}

Actor* spawnEntity(int dimId, std::string const& type, Vec3 const& pos) {
    auto* bs = blockSource(dimId);
    if (!bs) return nullptr;
    ActorUniqueID id{};
    return CommandUtils::spawnEntityAt(*bs, pos, ActorDefinitionIdentifier(type), id, nullptr);
}

Actor* spawnItem(int dimId, ItemStack const& item, Vec3 const& pos, int pickupDelay) {
    auto* bs = blockSource(dimId);
    auto* lv = level();
    if (!bs || !lv) return nullptr;
    auto* entity = lv->getSpawner().spawnItem(*bs, item, nullptr, pos, 0);
    if (entity) entity->mPickupDelay = pickupDelay;
    return entity;
}

void removeEntity(Actor& actor) {
    if (actor.isPlayer()) return;
    actor.despawn();
}

std::vector<Actor*> actorsOfType(int dimId, std::string const& type) {
    std::vector<Actor*> out;
    auto*               lv = level();
    if (!lv) return out;
    for (auto* a : lv->getRuntimeActorList()) {
        if (!isValid(a) || (int)a->getDimensionId() != dimId) continue;
        if (!type.empty() && a->getTypeName() != type) continue;
        out.push_back(a);
    }
    return out;
}

std::vector<Actor*> actorsNear(int dimId, Vec3 const& center, float maxDistance, std::string const& type) {
    std::vector<Actor*> out;
    for (auto* a : actorsOfType(dimId, type)) {
        if (a->getPosition().distanceTo(center) <= maxDistance) out.push_back(a);
    }
    return out;
}

// ---- properties -------------------------------------------------------------
namespace {
PropertyComponent* propsOf(Actor const& actor) {
    auto& ctx = const_cast<Actor&>(actor).getEntityContext();
    auto  ref = ctx.tryGetComponent<PropertyComponent>();
    return ref ? ref.as_ptr() : nullptr;
}
} // namespace

std::optional<PropertyValue> getProperty(Actor const& actor, std::string const& name) {
    auto* props = propsOf(actor);
    if (!props) return std::nullopt;
    auto v = props->mPropertyContainer->getValueVariant(HashedString::computeHash(name));
    if (!v) return std::nullopt;
    return std::visit([](auto&& x) -> PropertyValue { return x; }, *v);
}

std::optional<std::string> getPropertyString(Actor const& actor, std::string const& name) {
    auto v = getProperty(actor, name);
    if (!v || !std::holds_alternative<std::string>(*v)) return std::nullopt;
    return std::get<std::string>(*v);
}

std::optional<int> getPropertyInt(Actor const& actor, std::string const& name) {
    auto v = getProperty(actor, name);
    if (!v) return std::nullopt;
    if (auto* i = std::get_if<int>(&*v)) return *i;
    if (auto* f = std::get_if<float>(&*v)) return (int)*f;
    return std::nullopt;
}

std::optional<bool> getPropertyBool(Actor const& actor, std::string const& name) {
    auto v = getProperty(actor, name);
    if (!v) return std::nullopt;
    if (auto* b = std::get_if<bool>(&*v)) return *b;
    return std::nullopt;
}

bool setProperty(Actor& actor, std::string const& name, PropertyValue const& value) {
    auto* props = propsOf(actor);
    if (!props) return false;
    // BDS 26.60 no longer exports tryQueueVariantValue; dispatch to the typed setters.
    auto hash = HashedString::computeHash(name);
    return std::visit(
        [&](auto&& x) -> bool {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, bool>) return ActorPropertyUtils::tryQueueBoolValue(*props, actor, hash, x);
            else if constexpr (std::is_same_v<T, int>) return ActorPropertyUtils::tryQueueIntValue(*props, actor, hash, x);
            else if constexpr (std::is_same_v<T, float>) return ActorPropertyUtils::tryQueueFloatValue(*props, actor, hash, x);
            else return ActorPropertyUtils::tryQueueEnumIndexValueByString(*props, actor, hash, std::string(x));
        },
        value
    );
}

// ---- dynamic ------------------------------------------------------------------
namespace {
std::unordered_map<ActorId, std::unordered_map<std::string, DynamicValue>>& dynStore() {
    static std::unordered_map<ActorId, std::unordered_map<std::string, DynamicValue>> store;
    return store;
}
} // namespace

void setDynamic(ActorId id, std::string const& key, std::optional<DynamicValue> value) {
    auto& s = dynStore();
    if (value) s[id][key] = *value;
    else if (auto it = s.find(id); it != s.end()) it->second.erase(key);
}

std::optional<DynamicValue> getDynamic(ActorId id, std::string const& key) {
    auto& s  = dynStore();
    auto  it = s.find(id);
    if (it == s.end()) return std::nullopt;
    auto jt = it->second.find(key);
    if (jt == it->second.end()) return std::nullopt;
    return jt->second;
}

bool getDynamicBool(ActorId id, std::string const& key, bool fallback) {
    auto v = getDynamic(id, key);
    if (!v) return fallback;
    if (auto* b = std::get_if<bool>(&*v)) return *b;
    return fallback;
}

void clearDynamic(ActorId id) { dynStore().erase(id); }

// ---- health -------------------------------------------------------------------
namespace {
BaseAttributeMap& attrMap(Actor& actor) { return *const_cast<BaseAttributeMap*>(actor.getAttributes().get()); }

AttributeInstance const* attr(Actor const& actor, Attribute const& a) {
    auto ref = actor.getAttribute(a);
    return ref.mPtr;
}
} // namespace

float currentHealth(Actor const& actor) {
    auto* a = attr(actor, SharedAttributes::HEALTH());
    return a ? a->mCurrentValue : (float)actor.getHealth();
}

float maxHealth(Actor const& actor) {
    auto* a = attr(actor, SharedAttributes::HEALTH());
    return a ? a->mCurrentMaxValue : (float)actor.getMaxHealth();
}

void setHealth(Actor& actor, float value) { (void)attrMap(actor).setCurrentValue(SharedAttributes::HEALTH(), value); }

void resetHealthToMax(Actor& actor) { setHealth(actor, maxHealth(actor)); }

bool applyDamage(Actor& target, float amount, DamageCause cause, Actor* attacker) {
    using SharedTypes::Legacy::ActorDamageCause;
    ActorDamageCause c = ActorDamageCause::Override;
    switch (cause) {
    case DamageCause::Override: c = ActorDamageCause::Override; break;
    case DamageCause::EntityAttack: c = ActorDamageCause::EntityAttack; break;
    case DamageCause::Projectile: c = ActorDamageCause::Projectile; break;
    case DamageCause::EntityExplosion: c = ActorDamageCause::EntityExplosion; break;
    case DamageCause::Fire: c = ActorDamageCause::Fire; break;
    }
    if (attacker) return target.hurtByCause(amount, c, *attacker);
    return target.hurtByCause(amount, c);
}

void kill(Actor& actor) { actor.kill(); }

float movementSpeed(Actor const& actor) {
    auto* a = attr(actor, SharedAttributes::MOVEMENT_SPEED());
    return a ? a->mCurrentValue : 0.1f;
}

float defaultMovementSpeed(Actor const& actor) {
    auto* a = attr(actor, SharedAttributes::MOVEMENT_SPEED());
    return a ? a->mDefaultValue : 0.1f;
}

void setMovementSpeed(Actor& actor, float value) {
    (void)attrMap(actor).setCurrentValue(SharedAttributes::MOVEMENT_SPEED(), value);
}

// ---- effects ------------------------------------------------------------------
namespace {
int effectId(std::string name) {
    if (name.starts_with("minecraft:")) name = name.substr(10);
    static const std::unordered_map<std::string, int> ids{
        {"speed", 1},          {"slowness", 2},         {"haste", 3},          {"mining_fatigue", 4},
        {"strength", 5},       {"instant_health", 6},   {"instant_damage", 7}, {"jump_boost", 8},
        {"nausea", 9},         {"regeneration", 10},    {"resistance", 11},    {"fire_resistance", 12},
        {"water_breathing", 13}, {"invisibility", 14},  {"blindness", 15},     {"night_vision", 16},
        {"hunger", 17},        {"weakness", 18},        {"poison", 19},        {"wither", 20},
        {"health_boost", 21},  {"absorption", 22},      {"saturation", 23},    {"levitation", 24},
        {"fatal_poison", 25},  {"conduit_power", 26},   {"slow_falling", 27},  {"bad_omen", 28},
        {"village_hero", 29},  {"darkness", 30},
    };
    auto it = ids.find(name);
    return it == ids.end() ? -1 : it->second;
}
} // namespace

void addEffect(Actor& actor, std::string const& name, int durationTicks, int amplifier, bool showParticles) {
    int id = effectId(name);
    if (id < 0) return;
    EffectDuration d{};
    d.mValue = durationTicks;
    MobEffectInstance inst((uint)id, d);
    inst.mAmplifier     = amplifier;
    inst.mEffectVisible = showParticles;
    actor.addEffect(inst);
}

void removeEffect(Actor& actor, std::string const& name) {
    int id = effectId(name);
    if (id >= 0) actor.removeEffect(id);
}

void clearEffects(Actor& actor) { actor.removeAllEffects(); }

// ---- player ---------------------------------------------------------------------
void     setGameMode(Player& player, GameMode mode) { player.setPlayerGameType(static_cast<GameType>((int)mode)); }
GameMode gameModeOf(Player const& player) { return static_cast<GameMode>((int)player.getPlayerGameType()); }

void resetLevel(Player& player) { player.resetPlayerLevel(); }
void addLevels(Player& player, int levels) { player.addLevels(levels); }
void addExperience(Player& player, int xp) { player.addExperience(xp); }

int levelOf(Player const& player) {
    auto* a = attr(player, Player::LEVEL());
    return a ? (int)a->mCurrentValue : 0;
}

int totalXp(Player& player) {
    int lvl = levelOf(player);
    return (int)Player::getXpNeededForLevelRange(0, lvl) + player.getXpEarnedAtCurrentLevel();
}

float hungerOf(Player const& player) {
    auto* a = attr(player, Player::HUNGER());
    return a ? a->mCurrentValue : 20.0f;
}

void setFood(Player& player, float hunger, float saturation) {
    auto set = [&](Attribute const& attribute, float value) {
        auto* a = attr(player, attribute);
        if (a && a->mCurrentValue != value) (void)attrMap(player).setCurrentValue(attribute, value);
    };
    set(Player::HUNGER(), hunger);
    set(Player::SATURATION(), saturation);
    set(Player::EXHAUSTION(), 0.0f);
}

void setInputPermission(Player& player, std::string const& permission, bool enabled) {
    runCommand(std::format("inputpermission set {} {} {}", target(player), permission, enabled ? "enabled" : "disabled"));
}

} // namespace xbf
