#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Flashbang.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Fragmentation.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace xbf::game::GrenadeSystem {

namespace {
std::unordered_map<ActorId, std::shared_ptr<GrenadeHandler>> gGrenades;
std::unordered_map<PlayerId, std::uint64_t>                  gLastJump; // tick
Subs                                                          gSubs;

// Per player, the tick in which they last let go of each kind of grenade (entity type id).
std::unordered_map<PlayerId, std::unordered_map<std::string, std::uint64_t>> gReleased;

constexpr int RELEASE_WINDOW = 10; // ticks: a grenade appears 3 to 4 after the button is released

std::uint64_t gClearedUntil = 0; // see clearAll()

constexpr GrenadeConfig kFlashbang{"xblockfire.throwing_flash", "xblockfire.flash_explode", "xblockfire.flash_bounce", 40, 20};
constexpr GrenadeConfig kSmoke{"xblockfire.throwing_smoke", "xblockfire.smoke_explode", "xblockfire.smoke_bounce", 70, 40};
constexpr GrenadeConfig kFragmentation{"xblockfire.throwing_frag", "xblockfire.frag_explode", "xblockfire.frag_bounce", 40, 20};
constexpr GrenadeConfig kIncendiary{"xblockfire.throwing_inc", "xblockfire.inc_explode", "xblockfire.inc_bounce", 0, 0};

// nullptr when the entity is not a grenade
std::shared_ptr<GrenadeHandler> createHandler(std::string const& typeId, ActorId id) {
    if (typeId == "xblockfire:flashbang") return std::make_shared<FlashbangHandler>(id, kFlashbang);
    if (typeId == "xblockfire:smoke_grenade") return std::make_shared<SmokeGrenadeHandler>(id, kSmoke);
    if (typeId == "xblockfire:fragmentation") return std::make_shared<FragmentationHandler>(id, kFragmentation);
    if (typeId == "xblockfire:incendiary_grenade") return std::make_shared<IncendiaryGrenadeHandler>(id, kIncendiary);
    return nullptr;
}

bool isOverhand(Actor const& grenade) { return prop::nativeInt(grenade, prop::kGrenadeThrowingType).value_or(0) == 0; }

// How far `eye` is from where the grenade came out: it may already have flown for a tick.
double distanceFromRelease(Vec3 const& eye, Actor const& grenade) {
    Vec3 at = location(grenade);
    return std::min(math::distance(eye, at), math::distance(eye, math::sub(at, velocity(grenade))));
}

// The grenade is spawned by the thrower's minecraft:spawn_entity component, which sets no projectile owner. The thrower is
// one of the players who have just let go of such a grenade; of several, the one at whose eyes it appeared. Nobody else is
// ever taken for it.
std::optional<PlayerId> findThrower(Actor& grenade, std::string const& typeId) {
    if (auto owner = playerOwnerOf(grenade)) return owner;
    constexpr double MAX_DISTANCE = 4.0;

    std::optional<PlayerId> best;
    double                  bestDistance = MAX_DISTANCE;
    for (auto const& [id, released] : gReleased) {
        auto tick = released.find(typeId);
        if (tick == released.end() || scheduler().currentTick() - tick->second > RELEASE_WINDOW) continue;
        auto* player = findPlayer(id);
        if (!player || dimensionOf(*player) != dimensionOf(grenade)) continue;
        double distance = distanceFromRelease(headLocation(*player), grenade);
        if (distance > bestDistance) continue;
        best         = id;
        bestDistance = distance;
    }
    if (best) gReleased[*best].erase(typeId); // one grenade per release
    return best;
}

bool jumpedJustNow(PlayerId const& player) {
    constexpr int WINDOW = 16; // ticks: a jump takes 12, and the grenade appears 3 to 4 after the button is released
    auto          jump   = gLastJump.find(player);
    return jump != gLastJump.end() && scheduler().currentTick() - jump->second <= WINDOW;
}

// A grenade flies a little above the crosshair, clearly more in a jump, at the same speed. Less and less towards straight
// up, so that a high throw stays one.
void tiltUp(Actor& grenade, std::optional<PlayerId> const& thrower) {
    constexpr double TILT = 5.0, JUMP_TILT = 15.0; // degrees, for a level throw
    double           tilt = thrower && jumpedJustNow(*thrower) ? JUMP_TILT : TILT;

    Vec3   v     = velocity(grenade);
    double level = std::hypot(v.x, v.z), speed = math::length(v);
    if (level < 1e-3) return;
    constexpr double RIGHT_ANGLE = std::numbers::pi / 2;
    double           pitch       = std::atan2(v.y, level);
    pitch += tilt / 90.0 * (RIGHT_ANGLE - std::abs(pitch));
    double flat = speed * std::cos(pitch) / level;
    setVelocity(grenade, math::v3(v.x * flat, speed * std::sin(pitch), v.z * flat));
}

} // namespace

void init() {
    gSubs.add(events::playerJump(), [](Player& player) { gLastJump[idOf(player)] = scheduler().currentTick(); });
    // the end of the use is what the behavior pack throws on
    gSubs.add(events::itemStopUse(), [](Player& player, ItemStack const& item, int) {
        constexpr std::string_view SUFFIX = "_item"; // xblockfire:flashbang_item throws xblockfire:flashbang
        std::string                type   = typeOf(item);
        if (!type.ends_with(SUFFIX)) return;
        type.resize(type.size() - SUFFIX.size());
        gReleased[idOf(player)][type] = scheduler().currentTick();
    });
    gSubs.add(events::playerLeave(), [](Player& player) {
        gLastJump.erase(idOf(player));
        gReleased.erase(idOf(player));
    });
    gSubs.add(events::actorSpawn(), [](Actor& grenade) {
        if (!isValid(&grenade)) return;
        ActorId id      = actorIdOf(grenade);
        auto    typeId  = typeIdOf(grenade);
        auto    handler = createHandler(typeId, id);
        if (!handler) return;
        if (scheduler().currentTick() < gClearedUntil) {
            scheduler().run([id] {
                if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
            });
            return;
        }
        Sound::playAt(handler->config().throwSound, dimensionOf(grenade), location(grenade), 3.0f);
        handler->ownerId  = findThrower(grenade, typeId);
        handler->overhand = isOverhand(grenade);
        gGrenades[id]     = handler;
        tiltUp(grenade, handler->ownerId);

        // The thrower's spawn_entity fires set_overhand / set_underhand right after the spawn: read
        // grenade:throwing_type lazily one tick later, then arm the fuse.
        scheduler().run([id] {
            auto h = getHandler(id);
            if (!h) return;
            auto* entity = findActor(id);
            if (!entity || !isValid(entity)) return;
            h->overhand = isOverhand(*entity);
            h->startFuse();
        });
    });

    // Handlers of grenades that never execute (despawned by the timer of the behavior pack).
    gSubs.add(events::actorRemoved(), [](ActorId id, std::string const&) { removeHandler(id); });
}

void shutdown() {
    gSubs.clear();
    gGrenades.clear();
    gLastJump.clear();
    gReleased.clear();
    gClearedUntil = 0;
}

std::shared_ptr<GrenadeHandler> getHandler(ActorId entityId) {
    auto it = gGrenades.find(entityId);
    return it == gGrenades.end() ? nullptr : it->second;
}

void removeHandler(ActorId entityId) { gGrenades.erase(entityId); }

void clearAll() {
    // Those that were let go but have not appeared yet would come out where the players are by then.
    gClearedUntil = scheduler().currentTick() + RELEASE_WINDOW;
    std::vector<ActorId> ids;
    for (auto const& [id, _] : gGrenades) ids.push_back(id);
    for (auto id : ids) {
        if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
        removeHandler(id);
    }
}

} // namespace xbf::game::GrenadeSystem
