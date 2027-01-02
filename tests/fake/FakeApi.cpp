#include "FakeApi.h"

#include "EngineStubs.h"

#include "xbf/api/ChunkLoading.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Mod.h"
#include "xbf/api/Output.h"
#include "xbf/api/Performance.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Sidebar.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/Game.h"
#include "xbf/game/settings/Ids.h"

#include "ll/api/io/Logger.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>

#include <process.h>

namespace {

xbf::ActorId gNextId   = 1;
double       gSteadyMs = 0;

// ---- like Events.cpp ----
bool                                                             gInstalled = false;
xbf::events::ProjectileHitBlockHandler                           gProjectileHandler;
xbf::events::PlayerDropHandler                                   gDropHandler;
xbf::events::PlayerPickUpHandler                                 gPickUpHandler;
xbf::events::PlayerSwingHandler                                  gSwingHandler;
std::vector<std::function<void()>>                               gAfterPacket;
std::map<xbf::ActorId, std::string>                              gKnownActors;
bool                                                             gActorsPrimed = false;
std::map<xbf::PlayerId, int>                                     gSlots;
std::set<xbf::PlayerId>                                          gSlotLeft;
std::vector<std::string>                                         gWatchedProps;
std::map<xbf::PlayerId, std::map<std::string, std::string>>      gPropValues;

std::map<xbf::PlayerId, bool>                                    gAlive;
std::map<std::pair<xbf::PlayerId, std::string>, bool>            gWaitingPermissions; // of dead players

bool isPlayer(fake::Actor const& actor) { return actor.type == "minecraft:player"; }

std::string propToString(xbf::PropertyValue const& value) {
    if (auto* s = std::get_if<std::string>(&value)) return *s;
    if (auto* b = std::get_if<bool>(&value)) return *b ? "true" : "false";
    if (auto* i = std::get_if<int>(&value)) return std::to_string(*i);
    return std::to_string(std::get<float>(value));
}

void noteSlot(fake::Actor& player) {
    auto it = gSlots.find(player.id);
    if (it != gSlots.end() && it->second != player.slot) gSlotLeft.insert(player.id);
}

void pollPlayers() {
    for (auto* p : xbf::allPlayers()) {
        auto& player = fake::of(*p);
        bool  left   = gSlotLeft.erase(player.id) > 0;
        auto [slot, isNew] = gSlots.try_emplace(player.id, player.slot);
        if (!isNew && (slot->second != player.slot || left)) {
            int previous = std::exchange(slot->second, player.slot);
            xbf::events::hotbarSlotChange().emit(*p, previous, player.slot);
        }
        for (auto const& name : gWatchedProps) {
            auto value = xbf::getProperty(*p, name);
            if (!value) continue;
            auto now              = propToString(*value);
            auto [known, isFirst] = gPropValues[player.id].try_emplace(name, now);
            if (isFirst || known->second == now) continue;
            auto old = std::exchange(known->second, now);
            xbf::events::playerPropertyChange().emit(*p, name, old, now);
        }
    }
}

void pollActors() {
    std::map<xbf::ActorId, std::string> now;
    std::vector<fake::Actor*>           spawned;
    for (auto const& actor : fake::world().actors) {
        if (actor->removed || isPlayer(*actor)) continue;
        now[actor->id] = actor->type;
        if (gActorsPrimed && !gKnownActors.contains(actor->id)) spawned.push_back(actor.get());
    }
    auto before   = std::exchange(gKnownActors, now);
    gActorsPrimed = true;
    for (auto const& [id, type] : before)
        if (!now.contains(id)) xbf::events::actorRemoved().emit(id, type);
    for (auto* actor : spawned)
        if (!actor->removed) xbf::events::actorSpawn().emit(actor->player());
}

void applyWaitingPermissions() {
    std::erase_if(gWaitingPermissions, [](auto const& entry) {
        auto* player = xbf::findPlayer(entry.first.first);
        if (player && fake::of(*player).deathScreen) return false;
        if (player) fake::of(*player).permissions[entry.first.second] = entry.second;
        return true;
    });
}

void walk(fake::Actor& player) {
    double const     SPEED = 0.2 * player.pace * (player.sneaking ? 0.45 : 1); // per tick
    auto             may   = player.permissions.find("lateral_movement");
    if (!player.walksTo || player.deathScreen || (may != player.permissions.end() && !may->second)) return;
    Vec3 way = xbf::math::sub(*player.walksTo, player.pos);
    way.y    = 0;
    double left = xbf::math::length(way);
    if (left < 0.01) player.pos = *std::exchange(player.walksTo, std::nullopt);
    else player.pos = xbf::math::add(player.pos, xbf::math::scale(way, SPEED / std::max(left, xbf::simulated::SLOWS_DOWN)));
}

void tick() {
    for (auto const& actor : fake::world().actors) walk(*actor);
    for (auto const& actor : fake::world().actors)
        if (actor->nextRot) actor->rot = *std::exchange(actor->nextRot, std::nullopt);
    if (gInstalled) {
        applyWaitingPermissions();
        // the order of onTick() in Events.cpp
        xbf::events::flushAfterPacket();
        xbf::preciseClock::onLevelTick();
        xbf::scheduler().tick();
        pollPlayers();
        pollActors();
        xbf::events::tick().emit();
    } else {
        gSteadyMs += 50;
    }
    for (auto const& actor : fake::world().actors) {
        if (actor->fadeEnds <= gSteadyMs) actor->white.reset();
        actor->freed = actor->removed;
    }
}

Vec2 rotationTo(Vec3 const& eye, Vec3 const& target) {
    constexpr double DEGREES   = 180 / std::numbers::pi;
    Vec3             direction = xbf::math::normalize(xbf::math::sub(target, eye));
    return {(float)(-std::asin(direction.y) * DEGREES), (float)(-std::atan2(direction.x, direction.z) * DEGREES)};
}

fake::Actor& add(std::string const& type, Vec3 const& pos) {
    auto& actor  = *fake::world().actors.emplace_back(std::make_unique<fake::Actor>());
    actor.vtable = fake::actorVtable();
    actor.id     = gNextId++;
    actor.type   = type;
    actor.pos    = pos;
    return actor;
}

fake::Actor& addPlayer(std::string const& name, Vec3 const& pos) {
    auto& player  = add("minecraft:player", pos);
    player.name   = name;
    player.nameTag = name;
    player.health = player.maxHealth = 40; // behavior pack
    if (gInstalled) gSlots[player.id] = player.slot;
    return player;
}

void die(fake::Actor& player, Actor* killer) {
    player.health      = 0;
    player.deathScreen = true;
    player.inUse.reset();
    xbf::events::playerDie().emit(player, killer);
}

bool damage(fake::Actor& victim, Actor* attacker, float amount) {
    using enum xbf::GameMode;
    if (victim.removed || victim.deathScreen) return false;
    if (isPlayer(victim) && (victim.mode == Creative || victim.mode == Spectator)) return false;
    victim.health -= amount;
    if (victim.health > 0 || victim.deathScreen) return true;
    if (isPlayer(victim)) die(victim, attacker);
    else victim.removed = true;
    return true;
}

ItemStack const EMPTY;

} // namespace

// ---- what the tests use ---------------------------------------------------------------------------------------------
namespace fake {

std::map<std::string, std::function<void(void*)>>& baseConfigs() {
    static std::map<std::string, std::function<void(void*)>> configs;
    return configs;
}
World& world() {
    static World instance;
    return instance;
}

void reset() {
    if (gInstalled) disable();
    world()   = {};
    gSteadyMs = 0;
    std::error_code ignored;
    std::filesystem::remove_all(dataFolder(), ignored);
}

std::filesystem::path const& dataFolder() {
    static auto folder = std::filesystem::temp_directory_path() / ("xblockfire-tests-" + std::to_string(_getpid()));
    return folder;
}

void enable() {
    gInstalled = true;
    xbf::game::init();
    xbf::scheduler().run([] { xbf::events::worldLoad().emit(); });
}

void disable() {
    xbf::game::shutdown();
    gInstalled = false;
    gKnownActors.clear();
    gActorsPrimed = false;
    gSlots.clear();
    gSlotLeft.clear();
    gWatchedProps.clear();
    gPropValues.clear();
    gAfterPacket.clear();
    gAlive.clear();
    gWaitingPermissions.clear();
}

void ticks(int count) {
    while (count-- > 0) tick();
}

Actor& of(::Actor const& actor) {
    auto& found = *reinterpret_cast<Actor*>(const_cast<::Actor*>(&actor));
    if (found.freed) {
        std::cout << "game/ used " << found.type << " " << found.name << " after it was gone: keep ids across ticks, not pointers\n";
        std::_Exit(3);
    }
    return found;
}

Actor& join(std::string const& name) {
    auto& player = addPlayer(name, world().spawn);
    player.xuid  = "xuid of " + name;
    xbf::events::playerJoin().emit(player);
    return player;
}

void leave(Actor& player) {
    xbf::events::playerLeave().emit(player);
    player.removed = true;
    gSlots.erase(player.id);
    gSlotLeft.erase(player.id);
    gPropValues.erase(player.id);
    gAlive.erase(player.id);
    for (auto const& actor : world().actors) actor->variants.erase(player.id); // gone on every client
}

void select(Actor& player, int slot) {
    player.slot = slot;
    noteSlot(player);
}

void use(Actor& player) {
    ItemStack            item = xbf::mainhandItem(player);
    xbf::events::ItemUse event{player, item};
    if (xbf::isEmpty(item)) return;
    xbf::events::itemUse().emit(event);
    if (!event.cancel && !player.deathScreen) player.inUse = item;
    xbf::events::useButton().emit(player);
}

void useOn(Actor& player) {
    if (!xbf::isEmpty(xbf::mainhandItem(player))) xbf::events::useButton().emit(player);
}

void release(Actor& player) {
    if (!player.inUse) return;
    ItemStack item = *player.inUse;
    xbf::events::itemReleaseUse().emit(player, item, 0);
    xbf::stopUsingItem(player);
}

void click(Actor& player) {
    use(player);
    release(player);
}

// The client's request takes the item out of its slot before Player::drop is called.
void drop(Actor& player) {
    ItemStack item = xbf::mainhandItem(player);
    if (xbf::isEmpty(item)) return;
    xbf::setAmount(player.inventory[player.slot], xbf::amountOf(item) - 1);
    xbf::setAmount(item, 1);
    if (!gDropHandler || !gDropHandler(player, item)) xbf::spawnItem(0, item, xbf::headLocation(player), 40);
    xbf::events::flushAfterPacket();
}

void jump(Actor& player) { xbf::events::playerJump().emit(player); }

bool attack(Actor& player, ::Actor& target) {
    if (gSwingHandler && gSwingHandler(player)) return false;
    xbf::events::leftClick().emit(player);
    xbf::events::playerAttack().emit(player, target);
    return true;
}

void leftClick(Actor& player) {
    if (!gSwingHandler || !gSwingHandler(player)) xbf::events::leftClick().emit(player);
}

void pickUp(Actor& player, ::Actor& itemEntity) {
    auto& entity = of(itemEntity);
    if (gPickUpHandler && gPickUpHandler(player, itemEntity)) return;
    for (auto& slot : player.inventory) {
        if (!xbf::isEmpty(slot)) continue;
        slot           = *entity.dropped;
        entity.removed = true;
        return;
    }
}

bool chat(Actor& player, std::string const& text) {
    xbf::events::PlayerChat event{player, text};
    xbf::events::playerChat().emit(event);
    return !event.cancel;
}

void respawn(Actor& player) {
    player.deathScreen = false;
    player.health      = player.maxHealth;
    player.pos         = world().spawn;
}

void aimAt(Actor& player, Vec3 const& target) {
    player.nextRot = rotationTo(xbf::headLocation(player), target);
    xbf::events::authInput().emit(player, *player.nextRot);
}

void hurt(Actor& victim, ::Actor* attacker, float amount) { damage(victim, attacker, amount); }

bool hitBlock(::Actor& projectile, xbf::BlockHit const& hit) {
    pollActors(); // its listeners may change the velocity
    return gProjectileHandler && gProjectileHandler(projectile, hit, Vec3{of(projectile).velocity});
}

std::vector<Actor*> ofType(std::string const& type) {
    std::vector<Actor*> found;
    for (auto const& actor : world().actors)
        if (!actor->removed && actor->type == type) found.push_back(actor.get());
    return found;
}

bool heard(Actor const& player, std::string const& sound) { return std::ranges::contains(player.sounds, sound); }

int countItems(Actor& player, std::string const& type) {
    int count = xbf::typeOf(player.cursor) == type ? xbf::amountOf(player.cursor) : 0;
    for (auto const& item : player.inventory)
        if (xbf::typeOf(item) == type) count += xbf::amountOf(item);
    return count;
}

int logged(std::string const& text) {
    return (int)std::ranges::count_if(world().log, [&](auto const& line) { return line.contains(text); });
}

} // namespace fake

// ---- xbf/api --------------------------------------------------------------------------------------------------------
namespace xbf {

using fake::dataOf;
using fake::of;
using fake::world;

// ---- Mod.h ----
std::filesystem::path dataDir() { return fake::dataFolder(); }
std::string           modVersion() { return "test"; }

// ---- Server.h ----
ll::io::Logger& logger() {
    alignas(ll::io::Logger) static char memory[sizeof(ll::io::Logger)]; // EngineStubs.cpp does not look at it
    return *reinterpret_cast<ll::io::Logger*>(memory);
}

PlayerId           idOf(Player const& player) { return of(player).id; }
ActorId            actorIdOf(Actor const& actor) { return of(actor).id; }
std::string        nameOf(Player const& player) { return of(player).name; }
std::string        xuidOf(Player const& player) { return of(player).xuid; }
bool               isOperator(Player& player) { return of(player).op; }
std::optional<int> pingOf(Player const& player) { return of(player).ping; }
std::string        connectionInfo(Player const&) { return "test"; }

Actor* findActor(ActorId id) {
    for (auto const& actor : world().actors)
        if (!actor->removed && actor->id == id) return &actor->player();
    return nullptr;
}
Player* findPlayer(PlayerId id) { return asPlayer(findActor(id)); }
Player* findPlayerByName(std::string const& name) {
    for (auto* player : allPlayers())
        if (nameOf(*player) == name) return player;
    return nullptr;
}
std::vector<Player*> allPlayers() {
    std::vector<Player*> players;
    for (auto* player : fake::ofType("minecraft:player")) players.push_back(&player->player());
    return players;
}
std::vector<Player*> playersInDimension(int dimId) { return dimId == 0 ? allPlayers() : std::vector<Player*>{}; }

std::string blockTypeAt(int, BlockPos const& pos) {
    auto it = world().blocks.find({pos.x, pos.y, pos.z});
    if (it != world().blocks.end()) return it->second;
    return pos.y < world().ground ? "minecraft:stone" : "minecraft:air";
}
Vec3 defaultSpawnLocation() { return world().spawn; }
void setImmediateRespawn(bool on) { world().immediateRespawn = on; }
bool runCommand(std::string const& command) {
    world().commands.push_back(command);
    return true;
}
void setGameRule(std::string const& rule, std::string const& value) { world().gameRules[rule] = value; }

// ---- HeldBlocks.h ----
void HeldBlocks::hold(std::vector<BlockPos> cells) { world().heldBlocks = std::move(cells); }

// ---- Actors.h ----
std::string typeIdOf(Actor const& actor) { return of(actor).type; }
Player*     asPlayer(Actor* actor) { return actor && isPlayer(of(*actor)) ? static_cast<Player*>(actor) : nullptr; }
bool        isValid(Actor const* actor) { return actor && !of(*actor).removed; }
int         dimensionOf(Actor const&) { return 0; }
Vec3        location(Actor const& actor) { return of(actor).pos; }
Vec3        headLocation(Actor const& actor) {
    auto const& a = of(actor);
    return isPlayer(a) ? math::add(a.pos, Vec3{0, a.sneaking ? 1.27f : 1.62f, 0}) : a.pos;
}
Vec3 viewDirection(Actor const& actor) {
    double pitch = of(actor).rot.x * std::numbers::pi / 180, yaw = of(actor).rot.y * std::numbers::pi / 180;
    return math::v3(-std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch));
}
Vec2 rotation(Actor const& actor) { return of(actor).rot; }
void setRotation(Actor& actor, Vec2 const& rot) { of(actor).rot = rot; }
Vec3 velocity(Actor const& actor) { return of(actor).velocity; }
void setVelocity(Actor& actor, Vec3 const& v) { of(actor).velocity = v; }
void addPlayerVelocity(Player& player, Vec3 const& change) { of(player).velocity = math::add(of(player).velocity, change); }
bool isSneaking(Actor const& actor) { return of(actor).sneaking; }
bool isOnGround(Actor const& actor) { return of(actor).onGround; }
AABB hitbox(Actor const& actor) {
    auto const& a = of(actor);
    float       width = isPlayer(a) ? 0.3f : 0.125f, height = !isPlayer(a) ? 0.25f : a.sneaking ? 1.5f : 1.8f;
    if (a.type == game::EntityIds::DroppedC4) width = 0.25f, height = 0.5f; // as in the behavior pack
    if (a.type == "xblockfire:dropped_gun") width = 0.4f, height = 0.4f;
    return AABB{math::sub(a.pos, Vec3{width, 0, width}), math::add(a.pos, Vec3{width, height, width})};
}
std::optional<PlayerId> playerOwnerOf(Actor const& projectile) { return of(projectile).owner; }
void                    teleport(Actor& actor, Vec3 const& pos) { of(actor).pos = of(actor).viewPos = pos; }
void                    teleport(Actor& actor, Vec3 const& pos, Vec2 const& rot) {
    teleport(actor, pos);
    of(actor).rot = rot;
}

std::string nameTagOf(Player const& player) { return of(player).nameTag; }
void        setNameTag(Player& player, std::string const& name) { of(player).nameTag = name; }

bool addTag(Actor& actor, std::string const& tag) { return of(actor).tags.insert(tag).second; }
bool removeTag(Actor& actor, std::string const& tag) { return of(actor).tags.erase(tag) > 0; }

ItemStack const* droppedItemOf(Actor const& actor) { return of(actor).dropped ? &*of(actor).dropped : nullptr; }
void             setDroppedAmount(Actor& itemEntity, int amount) { setAmount(*of(itemEntity).dropped, amount); }

Actor* spawnEntity(int, std::string const& type, Vec3 const& pos) { return &add(type, pos).player(); }
Actor* spawnItem(int, ItemStack const& item, Vec3 const& pos, int) {
    auto& entity   = add("minecraft:item", pos);
    entity.dropped = item;
    return &entity.player();
}
void removeEntity(Actor& actor) {
    if (!isPlayer(of(actor))) of(actor).removed = true;
}

std::vector<Actor*> actorsOfType(int dimId, std::string const& type) {
    std::vector<Actor*> found;
    if (dimId != 0) return found;
    for (auto const& actor : world().actors)
        if (!actor->removed && (type.empty() || actor->type == type)) found.push_back(&actor->player());
    return found;
}

std::optional<PropertyValue> getProperty(Actor const& actor, std::string_view name) {
    auto const& props = of(actor).props;
    auto        it    = props.find(std::string(name));
    return it == props.end() ? std::nullopt : std::optional(it->second);
}
template <class T>
std::optional<T> propertyAs(Actor const& actor, std::string_view name) {
    auto value = getProperty(actor, name);
    auto* typed = value ? std::get_if<T>(&*value) : nullptr;
    return typed ? std::optional(*typed) : std::nullopt;
}
std::optional<std::string> getPropertyString(Actor const& actor, std::string_view name) { return propertyAs<std::string>(actor, name); }
std::optional<int> getPropertyInt(Actor const& actor, std::string_view name) {
    if (auto f = propertyAs<float>(actor, name)) return (int)*f;
    return propertyAs<int>(actor, name);
}
std::optional<bool> getPropertyBool(Actor const& actor, std::string_view name) { return propertyAs<bool>(actor, name); }
bool setProperty(Actor& actor, std::string_view name, PropertyValue const& value) {
    of(actor).props[std::string(name)] = value;
    return true;
}
bool setPropertyNow(Player& player, std::string_view name, int value) {
    of(player).toldNow.push_back({std::string(name), value, (std::int64_t)preciseClock::nowMs()});
    return setProperty(player, name, value);
}

void                setAliveFlag(PlayerId id, bool alive) { gAlive[id] = alive; }
std::optional<bool> aliveFlag(PlayerId id) {
    auto it = gAlive.find(id);
    return it == gAlive.end() ? std::nullopt : std::optional(it->second);
}
void clearAliveFlag(PlayerId id) { gAlive.erase(id); }
void clearAliveFlags() { gAlive.clear(); }

bool  hasLivingBody(Player const& player) { return of(player).health > 0; } // like the engine: also when the health of a dead body is set
float currentHealth(Actor const& actor) { return of(actor).health; }
float maxHealth(Actor const& actor) { return of(actor).maxHealth; }
void  setHealth(Actor& actor, float value) { of(actor).health = value; }
void  resetHealthToMax(Actor& actor) { of(actor).health = of(actor).maxHealth; }
bool  applyDamage(Actor& target, float amount) { return damage(of(target), nullptr, amount); }
void  setMovementSpeed(Actor& actor, float value) { of(actor).speed = value; }
void  addSlowness(Actor&, int) {}

GameMode gameModeOf(Player const& player) { return of(player).mode; }
void     setGameMode(Player& player, GameMode mode) { of(player).mode = mode; }
void     setHovering(Player& player, bool hovering) { of(player).hovering = hovering; }
void     restoreBlockUse(Player&) {}
void     resetLevel(Player& player) { of(player).xp = 0; }
void     addExperience(Player& player, int xp) { of(player).xp += xp; }
int      levelOf(Player const&) { return 0; }
int      totalXp(Player& player) { return of(player).xp; }
void     setFood(Player& player, float hunger, float) { of(player).food = hunger; }
void     setInputPermission(Player& player, std::string const& permission, bool enabled) {
    std::pair key{idOf(player), permission};
    // also just after the respawn, while an older value is still waiting: the last one counts
    if (of(player).deathScreen || gWaitingPermissions.contains(key)) gWaitingPermissions[key] = enabled;
    else of(player).permissions[permission] = enabled;
}
void forgetWaitingPermissions() { gWaitingPermissions.clear(); }

// ---- Items.h ----
ItemStack makeItem(ItemSpec const& spec) {
    ItemStack item;
    dataOf(item) = {
        .type        = spec.type,
        .amount      = spec.amount,
        .lock        = spec.lockMode,
        .keepOnDeath = spec.keepOnDeath,
        .name        = spec.nameTag.value_or(""),
        .lore        = spec.lore,
    };
    return item;
}
ItemStack makeItem(std::string const& type, int amount, ItemLockMode lockMode) {
    return makeItem(ItemSpec{.type = type, .amount = amount, .lockMode = lockMode});
}

bool         isEmpty(ItemStack const& item) { return dataOf(item).amount <= 0; }
std::string  typeOf(ItemStack const& item) { return isEmpty(item) ? std::string{} : dataOf(item).type; }
int          amountOf(ItemStack const& item) { return isEmpty(item) ? 0 : dataOf(item).amount; }
void         setAmount(ItemStack& item, int amount) { dataOf(item).amount = amount; }
void         setLockMode(ItemStack& item, ItemLockMode mode) { dataOf(item).lock = mode; }
ItemLockMode lockModeOf(ItemStack const& item) { return dataOf(item).lock; }
void         setDyeColor(ItemStack& item, int rgb) { dataOf(item).data["color"] = std::to_string(rgb); }
void         setSwiftSneak(ItemStack& item, int level) { dataOf(item).data["swift sneak"] = std::to_string(level); }
void         setKeepOnDeath(ItemStack& item, bool keep) { dataOf(item).keepOnDeath = keep; }
void         setNameTag(ItemStack& item, std::optional<std::string> const& name) { dataOf(item).name = name.value_or(""); }
void         setLore(ItemStack& item, std::vector<std::string> const& lore) { dataOf(item).lore = lore; }
bool         keepOnDeathOf(ItemStack const& item) { return !isEmpty(item) && dataOf(item).keepOnDeath; }
std::vector<std::string>   loreOf(ItemStack const& item) { return isEmpty(item) ? std::vector<std::string>{} : dataOf(item).lore; }
std::optional<std::string> nameTagOf(ItemStack const& item) {
    if (isEmpty(item) || dataOf(item).name.empty()) return std::nullopt;
    return dataOf(item).name;
}
std::optional<std::string> getItemData(ItemStack const& item, std::string const& key) {
    if (isEmpty(item)) return std::nullopt;
    auto it = dataOf(item).data.find(key);
    return it == dataOf(item).data.end() ? std::nullopt : std::optional(it->second);
}
void setItemData(ItemStack& item, std::string const& key, std::string const& value) { dataOf(item).data[key] = value; }

int              inventorySize(Player& player) { return (int)of(player).inventory.size(); }
ItemStack const& getSlot(Player& player, int slot) { return of(player).inventory.at(slot); }
void             setSlot(Player& player, int slot, ItemStack const& item) {
    setSlotAlone(player, slot, item);
    ++of(player).inventoriesSent;
}
void             setSlotAlone(Player& player, int slot, ItemStack const& item) { of(player).inventory.at(slot) = item; }
void             clearSlot(Player& player, int slot) { setSlot(player, slot, EMPTY); }
void removeItems(Player& player, std::function<bool(ItemStack const& item, int slot)> const& remove) {
    for (int slot = 0; slot < inventorySize(player); ++slot)
        if (!isEmpty(getSlot(player, slot)) && remove(getSlot(player, slot), slot)) clearSlot(player, slot);
    auto& cursor = of(player).cursor;
    if (!isEmpty(cursor) && remove(cursor, kNotInInventory)) cursor = EMPTY;
}
void clearInventory(Player& player) {
    removeItems(player, [](ItemStack const&, int) { return true; });
}
void clearItemType(Player& player, std::string const& type) {
    removeItems(player, [&](ItemStack const& item, int) { return typeOf(item) == type; });
}
std::optional<int> findItem(Player& player, std::string const& type) {
    for (int slot = 0; slot < inventorySize(player); ++slot)
        if (typeOf(getSlot(player, slot)) == type) return slot;
    return typeOf(of(player).cursor) == type ? std::optional(kNotInInventory) : std::nullopt;
}
void             closeContainer(Player&) {}
ItemStack const* itemInUse(Player& player) { return of(player).inUse ? &*of(player).inUse : nullptr; }
bool             isUsingItem(Player const& player) { return of(player).inUse.has_value(); }
void             stopUsingItem(Player& player) {
    if (!of(player).inUse) return;
    ItemStack item = *of(player).inUse;
    of(player).inUse.reset();
    events::itemStopUse().emit(player, item, 0);
}
int              selectedSlot(Player& player) { return of(player).slot; }
void             selectSlot(Player& player, int slot) { fake::select(of(player), slot); }
ItemStack const& mainhandItem(Player& player) { return getSlot(player, of(player).slot); }
Hotbar           getHotbar(Player& player) {
    Hotbar hotbar;
    for (int slot = 0; slot < kHotbarSize; ++slot) hotbar[slot] = getSlot(player, slot);
    return hotbar;
}
void sendHotbar(Player& player, Hotbar const& hotbar) {
    for (int slot = 0; slot < kHotbarSize; ++slot) setSlot(player, slot, hotbar[slot]);
}
void setArmor(Player& player, ArmorSlot slot, ItemStack const& item) { of(player).armor[(int)slot] = item; }

// ---- Output.h, Sidebar.h ----
void sendMessage(Player& player, std::string const& text) { of(player).messages.push_back(text); }
void setActionBar(Player& player, std::string const& text) { of(player).actionBar = text; }
void setTitle(Player& player, std::string const& title, std::string const& subtitle, int, int, int) {
    of(player).title    = title;
    of(player).subtitle = subtitle;
    ++of(player).titlesSent;
}
void setSubtitle(Player& player, std::string const& subtitle) {
    if (!of(player).title.empty()) of(player).subtitle = subtitle; // only with a title on the screen
    ++of(player).subtitlesSent;
}
void setBossBarText(Player& player, std::string const& text) { of(player).bossBar = text; }
void changeBossBarText(Player& player, std::string const& text) {
    if (!of(player).bossBar.empty()) of(player).bossBar = text;
}
void setPlayerList(Player& player, std::vector<ListRow> const& rows) {
    of(player).list.clear();
    for (auto const& row : rows) of(player).list.push_back(row.text);
    ++of(player).listsSent;
}
void setVariantFor(Player& viewer, Player& target, int variant) {
    if (variant) of(viewer).variants[idOf(target)] = variant;
    else of(viewer).variants.erase(idOf(target));
}
void playSound(Player& player, std::string const& id, SoundOptions const&) { of(player).sounds.push_back(id); }
void playSoundFor(std::vector<Player*> const& players, std::string const& id, Vec3 const&, float, float) {
    for (auto* player : players) of(*player).sounds.push_back(id);
}
void stopSound(Player& player, std::string const& id) { of(player).stoppedSounds.push_back(id); }
void spawnParticleInWorld(std::vector<Player*> const& players, std::string const& id, Vec3 const& at, MolangFloats const& vars) {
    fake::world().particles.push_back({id, at, vars});
    spawnParticleFor(players, id, at, vars);
}
void spawnParticleFor(std::vector<Player*> const& players, std::string const& id, Vec3 const& at, MolangFloats const& vars) {
    for (auto* player : players) of(*player).particles.push_back({id, at, vars});
}
void closeAllForms(Player& player) { ++of(player).formsClosed; }
void cameraShake(Player& player, float intensity, float, bool) {
    ++of(player).shakes;
    of(player).shake = intensity;
}
void cameraFade(Player& player, float fadeIn, float hold, float fadeOut, float red, float, float) {
    if (!hasLivingBody(player)) return;
    // As the client does it: merged with the one that is running, whose colour stays. The later one ends it.
    auto& to    = of(player);
    bool  white = to.fadeEnds > gSteadyMs ? to.white.has_value() : red > 0.5f;
    to.fades.push_back({fadeIn, hold, fadeOut, white});
    to.fadeEnds = std::max(to.fadeEnds, gSteadyMs + std::max(fadeIn + hold + fadeOut, 0.5f) * 1000);
    if (white) to.white = {hold, fadeOut};
    else to.white.reset();
}
void cameraFov(Player& player, float fov, float) {
    if (hasLivingBody(player)) of(player).fov = fov;
}
void clearCameraFov(Player& player) {
    if (hasLivingBody(player)) of(player).fov.reset();
}
void setCameraPreset(Player&, std::string const&) {}
void movePlayerView(Player& player, Vec3 const& pos, Vec2 const&) { of(player).viewPos = pos; }
void setBodyShown(Player& viewer, Player& target, bool shown) {
    if (shown) of(viewer).hiddenBodies.erase(of(target).id);
    else of(viewer).hiddenBodies.insert(of(target).id);
}
void hideHudElements(Player&, std::vector<std::string> const&) {}
void showHudElement(Player&, std::string const&) {}
void setSidebar(Player& player, std::string const& title, std::vector<ListRow> const& before, std::vector<ListRow> const& rows) {
    if (!before.empty() && (before.size() != of(player).sidebar.size() || (!rows.empty() && title != of(player).sidebarTitle))) {
        of(player).sidebarError = "another sidebar before";
    }
    of(player).sidebarTitle = title;
    of(player).sidebar.clear();
    for (auto const& row : rows) {
        auto [known, added] = of(player).sidebarTexts.emplace(row.id, row.text);
        if (known->second != row.text) of(player).sidebarError = "an id with two texts: " + row.text;
        of(player).sidebar.push_back(row.text);
    }
    ++of(player).sidebarsSent;
}
void removeSavedSidebar() {}

// ---- Raycast.h ----
namespace {
std::vector<AABB> solids() {
    auto  boxes = world().walls;
    float top   = (float)world().ground;
    boxes.push_back(AABB{Vec3{-1e5f, top - 1000, -1e5f}, Vec3{1e5f, top, 1e5f}});
    return boxes;
}

BlockFace faceAt(AABB const& box, Vec3 const& at) {
    using enum BlockFace;
    std::pair<float, BlockFace> const sides[] = {
        {std::abs(at.y - box.min.y), Down },
        {std::abs(at.y - box.max.y), Up   },
        {std::abs(at.z - box.min.z), North},
        {std::abs(at.z - box.max.z), South},
        {std::abs(at.x - box.min.x), West },
        {std::abs(at.x - box.max.x), East },
    };
    return std::ranges::min_element(sides, {}, &std::pair<float, BlockFace>::first)->second;
}
} // namespace

std::optional<BlockHit> getBlockFromRay(int, Vec3 const& origin, Vec3 const& direction, float maxDistance) {
    Vec3                  dir = math::normalize(direction);
    std::optional<double> nearest;
    AABB                  hitBox;
    if (math::length(dir) <= 0) return std::nullopt;
    for (auto const& box : solids()) {
        auto distance = rayBox(origin, dir, box, nearest.value_or(maxDistance));
        if (!distance || (nearest && *distance >= *nearest)) continue;
        nearest = distance;
        hitBox  = box;
    }
    if (!nearest) return std::nullopt;
    Vec3 at     = math::add(origin, math::scale(dir, *nearest));
    Vec3 inside = math::add(at, math::scale(dir, 0.001));
    return BlockHit{
        BlockPos{(int)std::floor(inside.x), (int)std::floor(inside.y), (int)std::floor(inside.z)},
        faceAt(hitBox, at), at
    };
}

bool isLineBlocked(int dimId, Vec3 const& a, Vec3 const& b) {
    double distance = math::distance(a, b) - 0.1;
    return distance > 0 && getBlockFromRay(dimId, a, math::sub(b, a), (float)distance).has_value();
}

std::vector<AABB> solidBoxes(int, Vec3 const& min, Vec3 const& max) {
    auto boxes = solids();
    std::erase_if(boxes, [&](AABB const& box) {
        return box.max.x <= min.x || box.min.x >= max.x || box.max.y <= min.y || box.min.y >= max.y || box.max.z <= min.z
            || box.min.z >= max.z;
    });
    return boxes;
}

bool areChunksLoaded(int, BlockPos const& pos, int) { return world().loaded && pos.x < world().loadedToX; }

// ---- SimulatedPlayers.h, ChunkLoading.h, Performance.h ----
Player* spawnSimulatedPlayer(std::string const& name, Vec3 const& pos) {
    auto& player     = addPlayer(name, pos);
    player.simulated = true;
    player.ping.reset();
    return &player.player();
}
bool isSimulated(Player const& player) { return of(player).simulated; }
bool respawnSimulated(Player& player) {
    if (!isSimulated(player) || hasLivingBody(player)) return false;
    fake::respawn(of(player));
    return true;
}
void disconnectSimulated(Player& player) {
    if (isSimulated(player)) fake::leave(of(player));
}

namespace simulated {
void walkTo(Player& player, Vec3 const& target, double pace) {
    if (!isSimulated(player)) return;
    of(player).walksTo = target;
    of(player).pace    = pace;
}
void stopWalking(Player& player) { of(player).walksTo.reset(); }
void jump(Player&) {}
void sneak(Player& player, bool on) {
    if (isSimulated(player)) of(player).sneaking = on;
}
void lookAt(Player& player, Vec3 const& point) {
    if (isSimulated(player)) of(player).nextRot = rotationTo(headLocation(player), point);
}
void selectSlot(Player& player, int slot) {
    if (isSimulated(player)) fake::select(of(player), slot);
}
void use(Player& player) {
    if (isSimulated(player)) fake::use(of(player));
}
void release(Player& player) {
    if (isSimulated(player)) fake::release(of(player));
}
void drop(Player& player) {
    if (isSimulated(player)) fake::drop(of(player));
}
void attack(Player& player, Actor& target) {
    if (isSimulated(player)) fake::attack(of(player), target);
}
} // namespace simulated

bool ChunkLoading::finished(Player& player) { return isSimulated(player) || of(player).mapLoaded; }
void ChunkLoading::forget(Player const&) {}
void ChunkLoading::forgetAll() {}

void   Performance::init(std::function<Hitch::Scene()>) {}
void   Performance::shutdown() {}
double Performance::tps() { return 20; }
double Performance::mspt() { return 1; }
std::vector<Hitch> Performance::recentHitches() { return world().hitches; }

} // namespace xbf

namespace xbf::preciseClock {
Scheduler& scheduler() {
    static Scheduler instance;
    return instance;
}
double steadyMs() { return gSteadyMs; }
void   setFine(bool) {}
void   onLevelTick() {
    for (int i = 0; i < 50 / STEP_MS; ++i) {
        gSteadyMs += STEP_MS;
        scheduler().tick();
    }
}
double rate() { return 100; }
} // namespace xbf::preciseClock

// ---- Events.h ----
namespace xbf::events {

#define XBF_SIGNAL(name, ...)                                                                                          \
    Signal<__VA_ARGS__>& name() {                                                                                      \
        static Signal<__VA_ARGS__> s;                                                                                  \
        return s;                                                                                                      \
    }

XBF_SIGNAL(itemUse, ItemUse&)
XBF_SIGNAL(useButton, Player&)
XBF_SIGNAL(blockUse, BlockUse&)
XBF_SIGNAL(playerChat, PlayerChat&)
XBF_SIGNAL(authInput, Player&, Vec2 const&)
XBF_SIGNAL(playerJump, Player&)
XBF_SIGNAL(itemReleaseUse, Player&, ItemStack const&, int)
XBF_SIGNAL(itemStopUse, Player&, ItemStack const&, int)
XBF_SIGNAL(itemCompleteUse, Player&, ItemStack const&, int)
XBF_SIGNAL(playerJoin, Player&)
XBF_SIGNAL(playerLeave, Player&)
XBF_SIGNAL(playerDie, Player&, Actor*)
XBF_SIGNAL(playerAttack, Player&, Actor&)
XBF_SIGNAL(leftClick, Player&)
XBF_SIGNAL(actorSpawn, Actor&)
XBF_SIGNAL(actorRemoved, ActorId, std::string const&)
XBF_SIGNAL(hotbarSlotChange, Player&, int, int)
XBF_SIGNAL(playerPropertyChange, Player&, std::string const&, std::string const&, std::string const&)
XBF_SIGNAL(tick)
XBF_SIGNAL(worldLoad)

#undef XBF_SIGNAL

bool slotChangePending(Player& player) {
    auto it = gSlots.find(idOf(player));
    return it != gSlots.end() && (it->second != selectedSlot(player) || gSlotLeft.contains(it->first));
}
void watchPlayerProperty(std::string const& name) {
    if (!std::ranges::contains(gWatchedProps, name)) gWatchedProps.push_back(name);
}
void setProjectileHitBlockHandler(ProjectileHitBlockHandler handler) { gProjectileHandler = std::move(handler); }
void setPlayerDropHandler(PlayerDropHandler handler) { gDropHandler = std::move(handler); }
void setPlayerPickUpHandler(PlayerPickUpHandler handler) { gPickUpHandler = std::move(handler); }
void setPlayerSwingHandler(PlayerSwingHandler handler) { gSwingHandler = std::move(handler); }
void runAfterPacket(std::function<void()> fn) { gAfterPacket.push_back(std::move(fn)); }
void flushAfterPacket() {
    while (!gAfterPacket.empty())
        for (auto& fn : std::exchange(gAfterPacket, {})) fn();
}

} // namespace xbf::events
