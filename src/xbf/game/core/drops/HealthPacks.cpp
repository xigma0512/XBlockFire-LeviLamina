#include "xbf/game/core/Room.h"
#include "xbf/game/core/drops/HealthPacks.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/drops/DropScatter.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace xbf::game::HealthPacks {

namespace {
constexpr char const* ENTITY    = "xblockfire:health_pack";
constexpr char const* EXPIRING  = "xblockfire:expiring"; // the model blinks
constexpr char const* SOUND     = "random.orb";
constexpr int         DIMENSION = 0;

constexpr std::size_t   LIMIT         = 16;     // then the oldest one goes
constexpr std::uint64_t WARNING_TICKS = 3 * 20; // how long it blinks
constexpr double        MAX_FALL      = 32;     // blocks from a death in the air to the floor
constexpr double        HALF_WIDTH    = 0.4;    // of what has to be touched, about the size of the model
constexpr double        HEIGHT        = 1.0;

struct Pack {
    RoomId        room;
    ActorId       entity;
    Vec3          floor;
    std::uint64_t goneTick;
    bool          expiring = false;
};

std::vector<Pack> gPacks; // the oldest first
Subs              gSubs;

void despawn(ActorId id) {
    if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
}

bool isWounded(Player& player) { return currentHealth(player) < maxHealth(player); }

bool touches(Player& player, Vec3 const& floor) {
    auto const box = hitbox(player);
    return box.min.x < floor.x + HALF_WIDTH && box.max.x > floor.x - HALF_WIDTH && box.min.z < floor.z + HALF_WIDTH
        && box.max.z > floor.z - HALF_WIDTH && box.min.y < floor.y + HEIGHT && box.max.y > floor.y;
}

// True when it is used up.
bool heal(Pack const& pack, std::vector<Player*>& wounded) {
    auto   nearest = wounded.end();
    double least   = 0;
    for (auto it = wounded.begin(); it != wounded.end(); ++it) {
        if (Rooms::of(**it).id() != pack.room || !touches(**it, pack.floor)) continue;
        double distance = math::distance(location(**it), pack.floor);
        if (nearest != wounded.end() && distance >= least) continue;
        nearest = it;
        least   = distance;
    }
    if (nearest == wounded.end()) return false;
    resetHealthToMax(**nearest);
    Sound::playOwn(SOUND, **nearest);
    wounded.erase(nearest); // does not need another one
    return true;
}

void tick() {
    if (gPacks.empty()) return;

    std::vector<Player*> wounded;
    for (auto* room : Rooms::all())
        for (auto* player : room->players())
            if (MemberManager::isFighting(*player) && hasLivingBody(*player) && dimensionOf(*player) == DIMENSION && isWounded(*player))
                wounded.push_back(player);

    auto now = scheduler().currentTick();
    std::erase_if(gPacks, [&](Pack& pack) {
        auto* entity = findActor(pack.entity);
        if (!entity || !isValid(entity)) return true;
        if (now >= pack.goneTick || heal(pack, wounded)) {
            removeEntity(*entity);
            return true;
        }
        if (!pack.expiring && now + WARNING_TICKS >= pack.goneTick) pack.expiring = setProperty(*entity, EXPIRING, true);
        return false;
    });
}
} // namespace

void init() {
    gSubs.add(events::tick(), tick);
    // One that a crash has left in the world comes with its chunk, maybe much later.
    gSubs.add(events::actorSpawn(), [](Actor& entity) {
        if (typeIdOf(entity) == ENTITY && !std::ranges::contains(gPacks, actorIdOf(entity), &Pack::entity)) removeEntity(entity);
    });
}

void shutdown() {
    gSubs.clear();
    clearAll();
}

void drop(Room& room, Vec3 const& place) {
    auto const& rules = room.rules().deathmatch;
    if (!rules.healthPacks) return;

    std::vector<Vec3> others;
    for (auto const& pack : gPacks)
        if (pack.room == room.id()) others.push_back(pack.floor);
    auto floor = DropScatter::findPlace(place, MAX_FALL, others);
    if (!floor) return;

    auto* entity = spawnEntity(DIMENSION, ENTITY, *floor);
    if (!entity) {
        xbf::logger().error("HealthPacks: failed to spawn {}", ENTITY);
        return;
    }
    if (others.size() >= LIMIT) {
        auto oldest = std::ranges::find(gPacks, room.id(), &Pack::room);
        despawn(oldest->entity);
        gPacks.erase(oldest);
    }
    gPacks.push_back({room.id(), actorIdOf(*entity), *floor, scheduler().currentTick() + rules.healthPackSeconds * 20});
}

void clearAll(RoomId room) {
    std::erase_if(gPacks, [room](Pack const& pack) {
        if (pack.room != room) return false;
        despawn(pack.entity);
        return true;
    });
}

void clearAll() {
    for (auto const& pack : gPacks) despawn(pack.entity);
    gPacks.clear();
}

} // namespace xbf::game::HealthPacks
