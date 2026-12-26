#include "xbf/game/core/drops/DropScatter.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"

#include "mc/world/actor/Actor.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace xbf::game::DropScatter {

namespace {
constexpr int    DIMENSION    = 0;
constexpr double MIN_REACH    = 0.7;
constexpr double MAX_REACH    = 1.8;
constexpr double STEP         = 0.2;  // between two checks along the way
constexpr double STEP_DOWN    = 0.6;  // per check: stairs and slabs, not a ledge
constexpr double KNEE         = 0.3;  // height at which nothing may be in the way
constexpr double HALF_WIDTH   = 0.4;  // of a dropped gun, the larger one
constexpr double HEADROOM     = 1.0;
constexpr double MIN_APART    = 0.9;
constexpr double HOP          = 0.25; // upward speed, blocks per tick
constexpr double SHORTFALL    = 1.25; // measured: friction at the start and the landing stops it about 20% early
constexpr int    SETTLE_TICKS = 30;

// Height of the floor below the point, at most `depth` down.
std::optional<double> floorBelow(double x, double y, double z, double depth) {
    auto hit = getBlockFromRay(DIMENSION, math::v3(x, y, z), math::v3(0, -1, 0), (float)depth);
    if (!hit) return std::nullopt;
    return hit->hitPos.y;
}

bool isFree(Vec3 const& floor) {
    Vec3 min = math::add(floor, math::v3(-HALF_WIDTH, 0.05, -HALF_WIDTH));
    Vec3 max = math::add(floor, math::v3(HALF_WIDTH, HEADROOM, HALF_WIDTH));
    for (auto const& box : solidBoxes(DIMENSION, min, max)) {
        if (box.min.x < max.x && box.max.x > min.x && box.min.y < max.y && box.max.y > min.y && box.min.z < max.z && box.max.z > min.z)
            return false;
    }
    auto block = blockTypeAt(DIMENSION, BlockPos{(int)std::floor(floor.x), (int)std::floor(floor.y + 0.1), (int)std::floor(floor.z)});
    return !block.contains("water") && !block.contains("lava");
}

// Follows the floor from `start` and returns the farthest good place within `reach`.
std::optional<Vec3> walk(Vec3 const& start, double angle, double reach) {
    Vec3                dir = math::v3(std::cos(angle), 0, std::sin(angle));
    Vec3                at  = start;
    std::optional<Vec3> best;
    for (double d = STEP; d <= reach; d += STEP) {
        Vec3 knee = math::add(at, math::v3(0, KNEE, 0));
        if (getBlockFromRay(DIMENSION, knee, dir, (float)STEP)) break;
        Vec3 next  = math::add(knee, math::scale(dir, STEP));
        auto floor = floorBelow(next.x, next.y, next.z, KNEE + STEP_DOWN);
        if (!floor || *floor > at.y + 0.1) break;
        at = math::v3(next.x, *floor, next.z);
        if (d >= MIN_REACH && isFree(at)) best = at;
    }
    return best;
}

// The floor a player stands on, which may be a ledge beside the middle of the feet; else (killed in a jump) the one below.
std::optional<Vec3> floorUnder(Vec3 const& feet, double fall = 3) {
    constexpr double SIDE = 0.28; // just inside the player's box
    for (double x : {0.0, -SIDE, SIDE})
        for (double z : {0.0, -SIDE, SIDE})
            if (auto y = floorBelow(feet.x + x, feet.y + KNEE, feet.z + z, KNEE + 0.1)) return math::v3(feet.x + x, *y, feet.z + z);
    auto y = floorBelow(feet.x, feet.y, feet.z, fall);
    if (!y) return std::nullopt;
    return math::v3(feet.x, *y, feet.z);
}

// The same place, but on top of the stair or slab that is partly below it.
Vec3 onTopOfStep(Vec3 const& floor) {
    Vec3 min = math::add(floor, math::v3(-HALF_WIDTH, 0.05, -HALF_WIDTH));
    Vec3 max = math::add(floor, math::v3(HALF_WIDTH, STEP_DOWN, HALF_WIDTH));
    Vec3 top = floor;
    for (auto const& box : solidBoxes(DIMENSION, min, max))
        if (box.min.x < max.x && box.max.x > min.x && box.min.z < max.z && box.max.z > min.z && box.max.y <= max.y)
            top.y = std::max(top.y, box.max.y);
    return top;
}

double flatDistance(Vec3 const& a, Vec3 const& b) { return std::hypot((double)a.x - b.x, (double)a.z - b.z); }
} // namespace

std::vector<std::optional<Vec3>> findSpots(Vec3 const& feet, int count) {
    constexpr int TRIES = 24;

    std::vector<std::optional<Vec3>> spots(count);
    auto start = floorUnder(feet);
    if (!start) return spots;
    double first = math::random() * 2 * std::numbers::pi;

    for (int i = 0; i < count; ++i) {
        for (int n = 0; n < TRIES && !spots[i]; ++n) {
            // around its own direction, and anywhere in the end
            double angle = first + 2 * std::numbers::pi * ((double)i / count + (math::random() - 0.5) * (n + 1) / TRIES);
            auto   spot  = walk(*start, angle, MIN_REACH + math::random() * (MAX_REACH - MIN_REACH) + STEP);
            bool   apart = std::none_of(spots.begin(), spots.begin() + i, [&](auto const& other) {
                return spot && other && flatDistance(*spot, *other) < MIN_APART;
            });
            if (apart) spots[i] = spot;
        }
    }
    return spots;
}

std::optional<Vec3> findPlace(Vec3 const& feet, double fall, std::vector<Vec3> const& others) {
    constexpr int TRIES = 24;

    auto start = floorUnder(feet, fall);
    if (!start) return std::nullopt;
    auto apart = [&](Vec3 const& spot) {
        return std::ranges::none_of(others, [&](Vec3 const& other) { return flatDistance(spot, other) < MIN_APART; });
    };
    for (Vec3 const& spot : {*start, onTopOfStep(*start)})
        if (isFree(spot) && apart(spot)) return spot;
    for (int n = 0; n < TRIES; ++n) {
        double reach = MIN_REACH + math::random() * (MAX_REACH - MIN_REACH) + STEP;
        auto   spot  = walk(*start, math::random() * 2 * std::numbers::pi, reach);
        if (spot && apart(*spot)) return spot;
    }
    return start; // no room, or too many others: a player was here, so the next one can be too
}

void toss(Actor& entity, Vec3 const& spot) {
    Vec3   from = location(entity);
    double dist = flatDistance(from, spot);
    if (dist <= 0) return;

    // Falling speed and drag of the engine: how far one unit of horizontal speed carries until the floor is reached.
    double y = from.y, up = HOP, share = 1, carried = 0;
    for (int t = 0; t < 40; ++t) {
        y += up;
        carried += share;
        if (up < 0 && y <= spot.y) break;
        up = (up - 0.08) * 0.98;
        share *= 0.91;
    }
    double speed = dist / carried * SHORTFALL;
    setVelocity(entity, math::v3((spot.x - from.x) / dist * speed, HOP, (spot.z - from.z) / dist * speed));

    scheduler().runTimeout(
        [id = actorIdOf(entity), from, spot, dist] {
            auto* thrown = findActor(id);
            if (!thrown || !isValid(thrown)) return; // picked up
            Vec3   now   = location(*thrown);
            double along = std::clamp(((now.x - from.x) * (spot.x - from.x) + (now.z - from.z) * (spot.z - from.z)) / (dist * dist), 0.0, 1.0);
            // Short of the place is fine: findSpots() checked the whole way.
            bool onWay = flatDistance(now, math::lerp(from, spot, along)) <= HALF_WIDTH && now.y >= spot.y - 0.3
                      && floorBelow(now.x, now.y + 0.1, now.z, 0.3); // not caught on an edge
            if (!onWay) teleport(*thrown, spot);
        },
        SETTLE_TICKS
    );
}

} // namespace xbf::game::DropScatter
