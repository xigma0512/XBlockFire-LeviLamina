#include "xbf/api/Actors.h"

#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"

#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/deps/shared_types/legacy/actor/ActorDamageCause.h"
#include "mc/network/MinecraftPackets.h"
#include "mc/network/packet/PlayerInputTick.h"
#include "mc/network/packet/SetActorDataPacket.h"
#include "mc/network/packet/SetActorMotionPacket.h"
#include "mc/server/commands/CommandUtils.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDefinitionIdentifier.h"
#include "mc/world/actor/item/ItemActor.h"
#include "mc/world/actor/player/AbilitiesIndex.h"
#include "mc/world/actor/player/AbilitiesLayer.h"
#include "mc/world/actor/player/Ability.h"
#include "mc/world/actor/player/LayeredAbilities.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/state/ActorPropertyUtils.h"
#include "mc/world/actor/state/PropertyComponent.h"
#include "mc/world/actor/state/PropertyGroup.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeModifier.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/attribute/BaseAttributeMap.h"
#include "mc/world/attribute/SharedAttributes.h"
#include "mc/world/effect/EffectDuration.h"
#include "mc/world/effect/MobEffectInstance.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/GameType.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Spawner.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <unordered_map>

namespace xbf {

std::string typeIdOf(Actor const& actor) { return actor.getTypeName(); }
Player*     asPlayer(Actor* actor) { return (actor && actor->isPlayer()) ? static_cast<Player*>(actor) : nullptr; }
bool        isValid(Actor const* actor) { return actor && !static_cast<bool>(actor->mRemoved) && actor->isInWorld(); }
int         dimensionOf(Actor const& actor) { return (int)actor.getDimensionId(); }
Vec3        location(Actor const& actor) { return actor.getFeetPos(); }
Vec3        headLocation(Actor const& actor) { return actor.getHeadPos(); }
Vec3        viewDirection(Actor const& actor) { return actor.getViewVector(1.0f); }
Vec2        rotation(Actor const& actor) { return actor.getRotation(); }
void        setRotation(Actor& actor, Vec2 const& rot) { const_cast<Vec2&>(actor.getRotation()) = rot; }

Vec3 velocity(Actor const& actor) { return actor.getPosDelta(); }

void setVelocity(Actor& actor, Vec3 const& v) {
    const_cast<Vec3&>(actor.getPosDelta()) = v;
    actor.sendMotionPacketIfNeeded();
}

void addPlayerVelocity(Player& player, Vec3 const& change) {
    auto& velocity = const_cast<Vec3&>(player.getPosDelta());
    velocity       = math::add(velocity, change);
    if (player.isSimulatedPlayer()) return;
    // As the engine reports a knockback. With the tick of the input this velocity belongs to, the client can apply it
    // there and repeat what came after, so that a jump or a turn made in the meantime is not lost.
    auto packet = std::static_pointer_cast<SetActorMotionPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetActorMotion));
    packet->mRuntimeId = player.getRuntimeID();
    packet->mMotion    = velocity;
    packet->mTick      = PlayerInputTick(player.getEntityContext());
    packet->sendTo(player);
}

bool isSneaking(Actor const& actor) { return actor.isSneaking(); }
bool isOnGround(Actor const& actor) { return actor.isOnGround(); }
AABB hitbox(Actor const& actor) { return actor.getAABB(); }

std::optional<PlayerId> playerOwnerOf(Actor const& projectile) {
    auto* owner = projectile.getPlayerOwner();
    return owner ? std::optional(idOf(*owner)) : std::nullopt;
}

void teleport(Actor& actor, Vec3 const& pos) { actor.teleport(pos, actor.getDimensionId()); }
void teleport(Actor& actor, Vec3 const& pos, Vec2 const& rot) { actor.teleport(pos, actor.getDimensionId(), rot); }

std::string nameTagOf(Player const& player) { return player.getNameTag(); }
void        setNameTag(Player& player, std::string const& name) { player.setNameTag(name); }

bool addTag(Actor& actor, std::string const& tag) { return actor.addTag(tag); }
bool removeTag(Actor& actor, std::string const& tag) { return actor.removeTag(tag); }

ItemStack const* droppedItemOf(Actor const& actor) {
    if (!actor.isType(ActorType::ItemEntity)) return nullptr;
    return &static_cast<ItemActor const&>(actor).item();
}

void setDroppedAmount(Actor& itemEntity, int amount) { setAmount(static_cast<ItemActor&>(itemEntity).item(), amount); }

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

// ---- properties -------------------------------------------------------------
namespace {
PropertyComponent* propsOf(Actor const& actor) {
    auto& ctx = const_cast<Actor&>(actor).getEntityContext();
    auto  ref = ctx.tryGetComponent<PropertyComponent>();
    return ref ? ref.as_ptr() : nullptr;
}
} // namespace

std::optional<PropertyValue> getProperty(Actor const& actor, std::string_view name) {
    auto* props = propsOf(actor);
    if (!props) return std::nullopt;
    auto v = props->mPropertyContainer->getValueVariant(HashedString::computeHash(name));
    if (!v) return std::nullopt;
    return std::visit([](auto&& x) -> PropertyValue { return x; }, *v);
}

std::optional<std::string> getPropertyString(Actor const& actor, std::string_view name) {
    auto v = getProperty(actor, name);
    if (!v || !std::holds_alternative<std::string>(*v)) return std::nullopt;
    return std::get<std::string>(*v);
}

std::optional<int> getPropertyInt(Actor const& actor, std::string_view name) {
    auto v = getProperty(actor, name);
    if (!v) return std::nullopt;
    if (auto* i = std::get_if<int>(&*v)) return *i;
    if (auto* f = std::get_if<float>(&*v)) return (int)*f;
    return std::nullopt;
}

std::optional<bool> getPropertyBool(Actor const& actor, std::string_view name) {
    auto v = getProperty(actor, name);
    if (!v) return std::nullopt;
    if (auto* b = std::get_if<bool>(&*v)) return *b;
    return std::nullopt;
}

bool setProperty(Actor& actor, std::string_view name, PropertyValue const& value) {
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

bool setPropertyNow(Player& player, std::string_view name, int value) {
    auto* props = propsOf(player);
    if (!props) return false;
    auto  hash     = HashedString::computeHash(name);
    auto& metadata = *props->mPropertyContainer->mPropertyGroup->mPropertyMetadata;
    auto  property = std::ranges::find_if(metadata, [&](PropertyMetadata const& it) { return it.mName->getHash() == hash; });
    if (property == metadata.end() || property->mType != PropertyMetadata::ContainedType::IntProperty) return false;

    // Not queued: a queued value is applied by the next tick, and the engine's own update could then still bring this client the
    // number before this one. Marked as changed, so that the engine sends it to everybody as usual.
    std::size_t index = property->mTypeArrayIndex;
    auto&       ints  = *props->mPropertyContainer->mValues->mIntValues;
    if (index >= ints.size()) return false;
    ints[index] = value;
    props->mDirtyIntProperties->set(index);

    if (player.isSimulatedPlayer()) return true;
    auto packet   = std::static_pointer_cast<SetActorDataPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetActorData));
    packet->mId   = player.getRuntimeID();
    packet->mTick = PlayerInputTick(player.getEntityContext()); // as in the engine's updates for the player's own client
    PropertySyncData::PropertySyncIntEntry entry;
    entry.mPropertyIndex = (uint)property->mOverallIndex;
    entry.mData          = value;
    packet->mSynchedProperties->mIntEntries->push_back(entry);
    packet->sendTo(player);
    return true;
}

// ---- alive --------------------------------------------------------------------
namespace {
std::unordered_map<PlayerId, bool> gAlive;
} // namespace

void setAliveFlag(PlayerId id, bool alive) { gAlive[id] = alive; }

std::optional<bool> aliveFlag(PlayerId id) {
    auto it = gAlive.find(id);
    return it == gAlive.end() ? std::nullopt : std::optional(it->second);
}

void clearAliveFlag(PlayerId id) { gAlive.erase(id); }
void clearAliveFlags() { gAlive.clear(); }

// ---- health -------------------------------------------------------------------
namespace {
BaseAttributeMap& attrMap(Actor& actor) { return *const_cast<BaseAttributeMap*>(actor.getAttributes().get()); }

AttributeInstance const* attr(Actor const& actor, Attribute const& a) {
    auto ref = actor.getAttribute(a);
    return ref.mPtr;
}
} // namespace

bool hasLivingBody(Player const& player) { return player.isAlive(); }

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

bool applyDamage(Actor& target, float amount) {
    return target.hurtByCause(amount, SharedTypes::Legacy::ActorDamageCause::Override);
}

void setMovementSpeed(Actor& actor, float value) {
    auto const& speed = SharedAttributes::MOVEMENT_SPEED();
    auto*       a     = attr(actor, speed);
    if (!a) return;
    auto differs = [value](float now) { return std::abs(now - value) > 1e-5f; };
    if (!differs(a->mDefaultValue) && (!a->mModifierList->empty() || !differs(a->mCurrentValue))) return;
    // The engine calculates the current value from the default one whenever an effect starts or ends.
    (void)attrMap(actor).setDefaultValue(speed, value);
    (void)attrMap(actor).setCurrentValue(speed, value);
}

// ---- effects ------------------------------------------------------------------
void addSlowness(Actor& actor, int durationTicks) {
    constexpr uint kSlowness = 2; // effect id
    EffectDuration d{};
    d.mValue = durationTicks;
    MobEffectInstance inst(kSlowness, d);
    inst.mAmplifier     = 0;
    inst.mEffectVisible = false;
    actor.addEffect(inst);
}

// ---- player ---------------------------------------------------------------------
GameMode gameModeOf(Player const& player) { return static_cast<GameMode>((int)player.getPlayerGameType()); }

void restoreBlockUse(Player& player) {
    if (player.removeTag("xblockfire:doors")) player.setAbility(AbilitiesIndex::DoorsAndSwitches, true);
    if (player.removeTag("xblockfire:containers")) player.setAbility(AbilitiesIndex::OpenContainers, true);
}

void setGameMode(Player& player, GameMode mode) { player.setPlayerGameType(static_cast<GameType>((int)mode)); }

void setHovering(Player& player, bool hovering) {
    // Only what changes: this sends all abilities at once, also those that are off while the client is still loading. After
    // a join they would stay off, and without "doors and switches" the drop key does nothing.
    for (auto index : {AbilitiesIndex::MayFly, AbilitiesIndex::Flying}) {
        if (player.getAbilities().getAbility(AbilitiesLayer::Base, index).mValue->mBoolVal != hovering) player.setAbility(index, hovering);
    }
}

void resetLevel(Player& player) { player.resetPlayerLevel(); }
void addExperience(Player& player, int xp) { player.addExperience(xp); }

int levelOf(Player const& player) {
    auto* a = attr(player, Player::LEVEL());
    return a ? (int)a->mCurrentValue : 0;
}

int totalXp(Player& player) {
    int lvl = levelOf(player);
    return (int)Player::getXpNeededForLevelRange(0, lvl) + player.getXpEarnedAtCurrentLevel();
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

namespace {
std::map<std::pair<PlayerId, std::string>, bool> gWaitingPermissions; // of dead players

void applyInputPermission(PlayerId id, std::string const& permission) {
    auto  it     = gWaitingPermissions.find({id, permission});
    auto* player = findPlayer(id);
    if (it == gWaitingPermissions.end()) return;
    if (player && !player->isAlive()) {
        scheduler().runTimeout([id, permission] { applyInputPermission(id, permission); }, 1);
        return;
    }
    if (player) runCommand(std::format("inputpermission set {} {} {}", target(*player), permission, it->second ? "enabled" : "disabled"));
    gWaitingPermissions.erase(it); // also when the player has left: everything is allowed again after a new join
}
} // namespace

void forgetWaitingPermissions() { gWaitingPermissions.clear(); }

void setInputPermission(Player& player, std::string const& permission, bool enabled) {
    PlayerId id = idOf(player);
    if (gWaitingPermissions.insert_or_assign({id, permission}, enabled).second) applyInputPermission(id, permission);
}

} // namespace xbf
