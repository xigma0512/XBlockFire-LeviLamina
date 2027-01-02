#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Flashbang.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Fragmentation.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/player/RoomAudience.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace xbf::game::GrenadeSystem {

namespace {
std::unordered_map<ActorId, std::shared_ptr<GrenadeHandler>> gGrenades;
std::unordered_map<PlayerId, std::uint64_t>                  gLastJump; // tick
Subs                                                          gSubs;

// Per player, when and where they last let go of each kind of grenade (entity type id).
struct Release {
    std::uint64_t tick;
    Vec3          at;
};
std::unordered_map<PlayerId, std::unordered_map<std::string, Release>> gReleased;

constexpr int RELEASE_WINDOW = 10; // ticks: a grenade appears 3 to 4 after the button is released

std::unordered_map<RoomId, std::uint64_t> gClearedUntil; // see clearAll()

using When = GrenadeFlight::Trigger::When;
constexpr GrenadeConfig kFlashbang{"xblockfire.throwing_flash", "xblockfire.flash_explode", "xblockfire.flash_bounce", {When::Fuse, 28}, 20};
constexpr GrenadeConfig kSmoke{"xblockfire.throwing_smoke", "xblockfire.smoke_explode", "xblockfire.smoke_bounce", {When::Rest, 24}, 24};
constexpr GrenadeConfig kFragmentation{"xblockfire.throwing_frag", "xblockfire.frag_explode", "xblockfire.frag_bounce", {When::Fuse, 30}, 20};
constexpr GrenadeConfig kIncendiary{"xblockfire.throwing_inc", "xblockfire.inc_explode", "xblockfire.inc_bounce", {When::Landing, 0}, 0};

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

// The grenade is spawned by the thrower's minecraft:spawn_entity component. The thrower is its owner or, without one, one of
// the players who have just let go of such a grenade; of several, the one at whose eyes it appeared. Nobody else is ever
// taken for it.
std::optional<PlayerId> findThrower(Actor& grenade, std::string const& typeId) {
    if (auto owner = playerOwnerOf(grenade)) return owner;
    constexpr double MAX_DISTANCE = 4.0;

    std::optional<PlayerId> best;
    double                  bestDistance = MAX_DISTANCE;
    for (auto const& [id, released] : gReleased) {
        auto release = released.find(typeId);
        if (release == released.end() || scheduler().currentTick() - release->second.tick > RELEASE_WINDOW) continue;
        auto* player = findPlayer(id);
        if (!player || dimensionOf(*player) != dimensionOf(grenade)) continue;
        double distance = distanceFromRelease(headLocation(*player), grenade);
        if (distance > bestDistance) continue;
        best         = id;
        bestDistance = distance;
    }
    return best;
}

// How the player has moved in a tick since letting go of this grenade. The engine's own velocity of a player is what is
// left of it after the friction. One grenade per release.
Vec3 takeMovement(PlayerId const& id, std::string const& typeId) {
    constexpr double FASTEST = 0.5; // blocks per tick: more is a teleport
    auto             release = gReleased[id].extract(typeId);
    auto*            player  = findPlayer(id);
    if (!release || !player) return math::v3(0, 0, 0);
    auto ticks = scheduler().currentTick() - release.mapped().tick + 1; // the button comes before the movement of its tick
    if (ticks > RELEASE_WINDOW) return math::v3(0, 0, 0);
    Vec3 way = math::scale(math::sub(location(*player), release.mapped().at), 1.0 / (double)ticks);
    return std::hypot(way.x, way.z) > FASTEST ? math::v3(0, 0, 0) : way;
}

bool jumpedJustNow(PlayerId const& player) {
    constexpr int WINDOW = 16; // ticks: a jump takes 12, and the grenade appears 3 to 4 after the button is released
    auto          jump   = gLastJump.find(player);
    return jump != gLastJump.end() && scheduler().currentTick() - jump->second <= WINDOW;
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
        gReleased[idOf(player)][type] = {scheduler().currentTick(), location(player)};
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
        auto   thrown = findThrower(grenade, typeId);
        RoomId room   = thrown ? MemberManager::roomOf(*thrown) : kFirstRoom;
        if (scheduler().currentTick() < gClearedUntil[room]) {
            scheduler().run([id] {
                if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
            });
            return;
        }
        RoomAudience::sound(room, dimensionOf(grenade), handler->config().throwSound, location(grenade), 3.0f);
        handler->ownerId  = thrown;
        handler->room     = room;
        handler->overhand = isOverhand(grenade);
        gGrenades[id]     = handler;
        auto const& thrower  = handler->ownerId;
        Vec3        movement = thrower ? takeMovement(*thrower, typeId) : math::v3(0, 0, 0);
        setVelocity(grenade, GrenadeFlight::launched(velocity(grenade), movement, thrower && jumpedJustNow(*thrower)));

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
    gClearedUntil.clear();
}

std::shared_ptr<GrenadeHandler> getHandler(ActorId entityId) {
    auto it = gGrenades.find(entityId);
    return it == gGrenades.end() ? nullptr : it->second;
}

GrenadeFlight::Trigger triggerOf(std::string const& productId) {
    auto handler = createHandler("xblockfire:" + productId, ActorId{});
    return handler ? handler->config().trigger : GrenadeFlight::Trigger{When::Landing, 0};
}

void removeHandler(ActorId entityId) { gGrenades.erase(entityId); }

void clearAll(RoomId room) {
    // Those that were let go but have not appeared yet would come out where the players are by then.
    gClearedUntil[room] = scheduler().currentTick() + RELEASE_WINDOW;
    std::vector<ActorId> ids;
    for (auto const& [id, handler] : gGrenades)
        if (handler->room == room) ids.push_back(id);
    for (auto id : ids) {
        if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
        removeHandler(id);
    }
}

} // namespace xbf::game::GrenadeSystem
