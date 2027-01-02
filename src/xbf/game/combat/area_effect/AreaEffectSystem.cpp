#include "xbf/game/combat/area_effect/AreaEffectSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/phys/AABB.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/RoomAudience.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace xbf::game::AreaEffectSystem {

namespace {
struct Smoke {
    RoomId                                   room;
    int                                      dimension;
    std::shared_ptr<std::vector<Vec3> const> puffs;
};

struct Fire {
    RoomId            room;
    int               dimension;
    std::vector<Vec3> ground;
};

std::map<TaskId, RoomId> gRunning;
std::map<TaskId, Smoke> gSmokes; // also while it fades
std::map<TaskId, Fire>  gFires;

void stop(TaskId task) {
    scheduler().clearRun(task);
    gRunning.erase(task);
    gFires.erase(task);
}

// One block column of a fire: its ground burns.
struct FireColumn {
    int    x, z;
    double ground; // y
    // y in each quarter: [x half][z half]. Flames stand on the steps of stairs, which `ground` does not know.
    std::array<std::array<double, 2>, 2> flames{};
};

// Fire spreads over the ground from where the grenade landed, column by column: a step of one block up or down does not
// stop it, a wall, a fence or a drop does, and it never gets to another floor.
std::vector<FireColumn> burningGround(int dimension, Vec3 const& landed, double radius) {
    constexpr double STEP       = 1.0;
    constexpr double HEIGHTS[]  = {0.1, STEP / 2 + 0.1, STEP + 0.1}; // above the ground, the lowest way over an obstacle first
    constexpr double PROBE      = 0.45; // where the ground of a column is measured. Not in its middle: stairs have an edge there
    constexpr int    SIDES[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    auto isClear = [&](Vec3 const& a, Vec3 const& b) { return !getBlockFromRay(dimension, a, math::sub(b, a), (float)math::distance(a, b)); };
    // The ground of the next column, reached from `from` on the ground of this one.
    auto spread = [&](Vec3 const& from, int x, int z) -> std::optional<Vec3> {
        Vec3 bottom = math::add(from, math::v3(0, HEIGHTS[0], 0));
        for (double height : HEIGHTS) {
            Vec3 above = math::add(from, math::v3(0, height, 0));
            if (height > HEIGHTS[0] && !isClear(bottom, above)) return std::nullopt; // a low ceiling
            Vec3 next = math::v3(x + PROBE, above.y, z + PROBE);
            if (!isClear(above, next)) continue;
            auto ground = getBlockFromRay(dimension, next, math::v3(0, -1, 0), (float)(height + STEP + 0.05));
            if (!ground || ground->face != BlockFace::Up) return std::nullopt;
            return ground->hitPos;
        }
        return std::nullopt;
    };

    int                          x0 = (int)std::floor(landed.x), z0 = (int)std::floor(landed.z);
    std::vector<FireColumn>      columns{{x0, z0, landed.y}};
    std::vector<Vec3>            points{landed}; // on the ground of each column
    std::set<std::array<int, 2>> seen{{x0, z0}};
    for (size_t i = 0; i < columns.size(); ++i) {
        for (auto const& side : SIDES) {
            int x = columns[i].x + side[0], z = columns[i].z + side[1];
            if ((x - x0) * (x - x0) + (z - z0) * (z - z0) > radius * radius || seen.contains({x, z})) continue;
            auto ground = spread(points[i], x, z);
            if (!ground) continue; // but maybe from another side
            seen.insert({x, z});
            columns.push_back({x, z, ground->y});
            points.push_back(*ground);
        }
    }
    return columns;
}

void findFlameHeights(int dimension, std::vector<FireColumn>& columns) {
    constexpr double STEP = 0.6; // stairs and slabs
    for (auto& column : columns) {
        for (int i = 0; i < 2; ++i) {
            for (int k = 0; k < 2; ++k) {
                Vec3 above = math::v3(column.x + 0.25 + i * 0.5, column.ground + STEP, column.z + 0.25 + k * 0.5);
                auto hit   = getBlockFromRay(dimension, above, math::v3(0, -1, 0), (float)(2 * STEP));
                column.flames[i][k] = hit && hit->face == BlockFace::Up ? hit->hitPos.y : column.ground;
            }
        }
    }
}

// On burning ground with at least a part of the body, or jumping over it.
bool standsInFire(Player const& player, std::vector<FireColumn> const& columns) {
    constexpr double REACH = 0.7;           // from the middle of a column: half a block, and most of half a player
    constexpr double SLOPE = 0.6;           // stairs: the ground is not level within a column
    double           above = isOnGround(player) ? SLOPE : 1.3; // a jump is 1.25 high

    Vec3 feet = location(player);
    return std::any_of(columns.begin(), columns.end(), [&](FireColumn const& column) {
        double height = feet.y - column.ground;
        return std::abs(feet.x - (column.x + 0.5)) < REACH && std::abs(feet.z - (column.z + 0.5)) < REACH && height > -SLOPE
            && height < above;
    });
}

void burnPlayers(FireAreaOptions const& options, std::vector<FireColumn> const& columns) {
    for (auto* player : MemberManager::getPlayers(options.room, {.is_alive = true})) {
        if (dimensionOf(*player) != options.dimension || !standsInFire(*player, columns)) continue;
        applyAreaDamage(*player, options.damagePerTick, options.sourcePlayer, options.weapon);
    }
}

// Every flame is a packet to every player, 590 per second, so they are spread over the ticks: a fifth of them in each, every
// flame once per CYCLE. The first three ticks have one in every column each, for the whole area to burn at once.
void drawFlames(FireAreaOptions const& options, std::vector<FireColumn> const& columns, int tick) {
    constexpr int CYCLE = 5, PER_COLUMN = 3;

    int cycleEnd = (tick + CYCLE - 1) / CYCLE * CYCLE;
    if (cycleEnd >= options.duration) return; // only whole cycles, and what is lit still burns for a while

    auto players = RoomAudience::of(options.room, options.dimension);
    for (int i = 0; i < (int)columns.size() * PER_COLUMN; ++i) {
        if (tick < PER_COLUMN ? i % PER_COLUMN != tick : i % CYCLE != tick % CYCLE) continue;
        auto const& column = columns[i / PER_COLUMN];
        double      dx = 0.5 + (math::random() - 0.5) * 0.8, dz = 0.5 + (math::random() - 0.5) * 0.8;
        double      y  = column.flames[dx >= 0.5][dz >= 0.5];
        spawnParticleFor(players, "minecraft:basic_flame_particle", math::v3(column.x + dx, y, column.z + dz));
    }
}

struct FireAreaState {
    FireAreaOptions         options;
    std::vector<FireColumn> columns; // drawn and hurting
    int                     elapsedTicks   = 0;
    int                     nextDamageTick = 0;
    TaskId                  taskId         = kNoTask;
};

// The air around a grenade as points half a block apart, eight in each block: enough to find the open part of a block that
// is not full (slab, stairs, fence, glass pane). The middle of such a block says nothing: it lies in or on the solid part.
class AirGrid {
public:
    using Point = std::array<int, 3>; // half blocks

    AirGrid(int dimension, Vec3 const& origin)
    : mOrigin(origin),
      mFirst{firstPoint(origin.x), firstPoint(origin.y), firstPoint(origin.z)},
      mPoints(SIZE * SIZE * SIZE) {
        double size = SIZE / 2.0;
        Vec3   min  = math::v3(mFirst[0] / 2.0, mFirst[1] / 2.0, mFirst[2] / 2.0);
        mBoxes      = solidBoxes(dimension, min, math::add(min, math::v3(size, size, size)));
        for (auto const& box : mBoxes) mark(box);
    }

    static Point blockOf(Point const& p) { return {p[0] >> 1, p[1] >> 1, p[2] >> 1}; }
    static Vec3  position(Point const& p) { return math::v3(p[0] / 2.0 + 0.25, p[1] / 2.0 + 0.25, p[2] / 2.0 + 0.25); }

    // Whether air gets from `p` to the next point along the axis.
    [[nodiscard]] bool isOpen(Point const& p, int axis) const { return !mPoints[index(p)].walls[axis]; }

    // The point where something that comes out of the grenade starts, in `block` if possible; nullopt: it is walled in.
    [[nodiscard]] std::optional<Point> start(Point const& block) const {
        std::optional<Point> best;
        double               bestDistance = 0;
        for (int i = 0; i < 6 * 6 * 6; ++i) { // the blocks around the grenade
            constexpr int SKIPPED = 2 * (SIDE - 1);
            Point         p{mFirst[0] + SKIPPED + i / 36, mFirst[1] + SKIPPED + i / 6 % 6, mFirst[2] + SKIPPED + i % 6};
            double        distance = math::distance(mOrigin, position(p)) + (blockOf(p) == block ? 0 : 10);
            if ((best && distance >= bestDistance) || mPoints[index(p)].solid || !isVisible(position(p))) continue;
            best         = p;
            bestDistance = distance;
        }
        return best;
    }

private:
    static constexpr int SIDE = 8; // blocks to each side of the one with the grenade
    static constexpr int SIZE = 2 * (2 * SIDE + 1);

    struct PointState {
        bool                solid = false;
        std::array<bool, 3> walls{}; // before the next point along each axis
    };

    static int firstPoint(double origin) { return 2 * ((int)std::floor(origin) - SIDE); }

    [[nodiscard]] std::size_t index(Point const& p) const {
        return (std::size_t)(((p[0] - mFirst[0]) * SIZE + p[1] - mFirst[1]) * SIZE + p[2] - mFirst[2]);
    }

    void mark(AABB const& box) {
        constexpr double TOUCHING = 0.01; // of a box, is not blocked
        Point            low, high;       // the points inside
        double const     min[] = {box.min.x, box.min.y, box.min.z}, max[] = {box.max.x, box.max.y, box.max.z};
        for (int i = 0; i < 3; ++i) {
            low[i]  = (int)std::ceil((min[i] + TOUCHING) * 2 - 0.5);
            high[i] = (int)std::floor((max[i] - TOUCHING) * 2 - 0.5);
        }
        forEach(low, high, [](PointState& point) { point.solid = true; });
        for (int axis = 0; axis < 3; ++axis) {
            Point from = low;
            --from[axis]; // the way from the point before the box leads into it, or through it if it is thin
            forEach(from, high, [axis](PointState& point) { point.walls[axis] = true; });
        }
    }

    template <class F>
    void forEach(Point low, Point high, F change) {
        for (int i = 0; i < 3; ++i) {
            low[i]  = std::max(low[i], mFirst[i]);
            high[i] = std::min(high[i], mFirst[i] + SIZE - 1);
        }
        for (int x = low[0]; x <= high[0]; ++x) {
            for (int y = low[1]; y <= high[1]; ++y) {
                for (int z = low[2]; z <= high[2]; ++z) change(mPoints[index({x, y, z})]);
            }
        }
    }

    // A box the grenade touches or is a little inside of does not count.
    [[nodiscard]] bool isVisible(Vec3 const& point) const {
        constexpr double TOUCHING = 0.01;

        Vec3   way      = math::sub(point, mOrigin);
        double distance = math::length(way);
        return std::none_of(mBoxes.begin(), mBoxes.end(), [&](AABB const& box) {
            auto hit = rayBox(mOrigin, math::normalize(way), box, distance);
            return hit && *hit > TOUCHING;
        });
    }

    Vec3                    mOrigin;
    Point                   mFirst;
    std::vector<PointState> mPoints;
    std::vector<AABB>       mBoxes;
};

// Where the puffs of a smoke are, nearest first: it spreads through the air and stops at walls.
std::vector<Vec3> smokePuffs(int dimension, Vec3 const& origin) {
    constexpr int RADIUS = 6, HEIGHT = 4; // blocks

    AirGrid        air(dimension, origin);
    AirGrid::Point middle{(int)std::floor(origin.x), (int)std::floor(origin.y + 0.5), (int)std::floor(origin.z)};
    auto           start = air.start(middle);
    if (!start) return {origin};
    middle = AirGrid::blockOf(*start);

    struct Puff {
        Vec3 sum; // of the points reached in this block
        int  points;
    };
    std::vector<Puff>                     puffs;
    std::map<AirGrid::Point, std::size_t> puffOf; // by block
    std::vector<AirGrid::Point>           reached{*start};
    std::set<AirGrid::Point>              seen{*start};
    for (std::size_t i = 0; i < reached.size(); ++i) {
        auto p     = reached[i];
        auto block = AirGrid::blockOf(p);
        // every fourth block: a puff is 2.5 blocks wide
        int x = block[0] - middle[0], y = block[1] - middle[1], z = block[2] - middle[2];
        if ((x & 1) == (y & 1) && (y & 1) == (z & 1)) {
            auto [it, isNew] = puffOf.try_emplace(block, puffs.size());
            if (isNew) puffs.push_back({math::v3(0, 0, 0), 0});
            auto& puff = puffs[it->second];
            puff.sum   = math::add(puff.sum, AirGrid::position(p));
            ++puff.points;
        }
        for (int axis = 0; axis < 3; ++axis) {
            for (int step : {1, -1}) {
                auto next   = p;
                next[axis] += step;
                auto   to   = AirGrid::blockOf(next);
                double dx = to[0] - middle[0], dy = to[1] - middle[1], dz = to[2] - middle[2];
                if ((dx * dx + dz * dz) / (RADIUS * RADIUS) + dy * dy / (HEIGHT * HEIGHT) > 1) continue;
                if (!air.isOpen(step > 0 ? p : next, axis) || !seen.insert(next).second) continue;
                reached.push_back(next);
            }
        }
    }

    std::vector<Vec3> places; // the middle of what was reached in each block
    for (auto const& puff : puffs) places.push_back(math::scale(puff.sum, 1.0 / puff.points));
    return places;
}
} // namespace

void createFireArea(FireAreaOptions const& options) {
    auto state     = std::make_shared<FireAreaState>();
    state->options = options;
    state->columns = burningGround(options.dimension, options.origin, options.radius);
    findFlameHeights(options.dimension, state->columns);

    state->taskId = scheduler().runInterval(
        [state] {
            auto const& opts = state->options;

            // Check for expiration
            if (state->elapsedTicks >= opts.duration) {
                stop(state->taskId);
                return;
            }

            drawFlames(opts, state->columns, state->elapsedTicks);

            // Handle damage
            if (state->elapsedTicks >= state->nextDamageTick) {
                burnPlayers(opts, state->columns);
                state->nextDamageTick += opts.damageInterval;
            }

            state->elapsedTicks++;
        },
        1
    );
    gRunning[state->taskId] = options.room;
    auto& fire = gFires[state->taskId];
    fire       = {options.room, options.dimension, {}};
    for (auto const& column : state->columns) fire.ground.push_back(math::v3(column.x + 0.5, column.ground, column.z + 0.5));
}

void createSmoke(int dimension, Vec3 const& origin, int duration, RoomId room) {
    constexpr int GROW  = 10; // ticks until it has its full size
    constexpr int CYCLE = 20; // ticks a smoke_cloud emitter runs
    // The end: smoke_fade is as dense for 2 seconds, while the last smoke_cloud goes, then it gets thinner for 2 seconds.
    constexpr int FADE_LIFE  = 80; // ticks a smoke_fade lives
    constexpr int CLOUD_LIFE = 60; // ticks until what a smoke_cloud emitter has made is gone
    constexpr int THIN       = 10; // ticks before the end: it can be seen through

    auto puffs   = std::make_shared<std::vector<Vec3> const>(smokePuffs(dimension, origin));
    auto elapsed = std::make_shared<int>(0);
    // Sent again and again instead of once with a long life: a player who was far away or joins late must see it too, and it
    // is gone soon after clearAll(). Only smoke_fade is sent once.
    TaskId task = scheduler().runInterval([room, dimension, puffs, elapsed, duration] {
        auto players = RoomAudience::of(room, dimension);
        for (size_t i = 0; i < puffs->size(); ++i) {
            int late = (int)(i * GROW / puffs->size()); // from the middle outwards; it goes the other way round
            if (*elapsed == duration - FADE_LIFE - late) spawnParticleFor(players, "xblockfire:smoke_fade", (*puffs)[i]);
            if (*elapsed >= duration - FADE_LIFE / 2 - CLOUD_LIFE) continue;
            int age = *elapsed - late;
            if (age < 0 || age % CYCLE != 0) continue;
            for (int k = age == 0 ? 3 : 1; k > 0; --k) spawnParticleFor(players, "xblockfire:smoke_cloud", (*puffs)[i]); // dense at once
        }
        ++*elapsed;
    });
    gRunning[task] = room;
    gSmokes[task]  = {room, dimension, puffs};
    scheduler().runTimeout([task] { stop(task); }, duration - FADE_LIFE + 1);
    scheduler().runTimeout([task] { gSmokes.erase(task); }, duration - THIN);
}

bool isSmokeBetween(int dimension, Vec3 const& a, Vec3 const& b, RoomId room) {
    constexpr double RADIUS = 1.2; // of a puff
    Vec3             way    = math::sub(b, a);
    double           length = math::length(way);
    way                     = math::normalize(way);
    return std::ranges::any_of(gSmokes, [&](auto const& entry) {
        auto const& [smokeRoom, smokeDimension, puffs] = entry.second;
        return smokeRoom == room && smokeDimension == dimension && std::ranges::any_of(*puffs, [&](Vec3 const& puff) {
            double along = std::clamp(math::dot(math::sub(puff, a), way), 0.0, length);
            return math::distance(puff, math::add(a, math::scale(way, along))) < RADIUS;
        });
    });
}

std::vector<Vec3> burningPlaces(int dimension, RoomId room) {
    std::vector<Vec3> places;
    for (auto const& [task, fire] : gFires)
        if (fire.room == room && fire.dimension == dimension) places.insert(places.end(), fire.ground.begin(), fire.ground.end());
    return places;
}

void clearAll(RoomId room) {
    std::erase_if(gRunning, [room](auto const& entry) {
        if (entry.second != room) return false;
        scheduler().clearRun(entry.first);
        return true;
    });
    std::erase_if(gSmokes, [room](auto const& entry) { return entry.second.room == room; });
    std::erase_if(gFires, [room](auto const& entry) { return entry.second.room == room; });
}

void clearAll() {
    for (auto const& [task, room] : gRunning) scheduler().clearRun(task);
    gRunning.clear();
    gSmokes.clear();
    gFires.clear();
}

} // namespace xbf::game::AreaEffectSystem
