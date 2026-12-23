#include "xbf/game/combat/area_effect/AreaEffectSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/player/MemberManager.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace xbf::game::AreaEffectSystem {

namespace {
std::set<TaskId> gRunning;

void stop(TaskId task) {
    scheduler().clearRun(task);
    gRunning.erase(task);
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
    for (auto* player : MemberManager::getPlayers({.is_alive = true})) {
        if (dimensionOf(*player) != options.dimension || !standsInFire(*player, columns)) continue;
        applyAreaDamage(*player, options.damagePerTick, options.sourcePlayer, options.weapon);
    }
}

struct FireAreaState {
    FireAreaOptions         options;
    std::vector<FireColumn> columns; // drawn and hurting
    int                     elapsedTicks   = 0;
    int                     nextDamageTick = 0;
    TaskId                  taskId         = kNoTask;
};

// Where the puffs of a smoke are, nearest first: it spreads from block to block and stops at walls.
std::vector<Vec3> smokePuffs(int dimension, Vec3 const& origin) {
    constexpr int RADIUS = 6, HEIGHT = 4; // blocks
    struct Cell {
        int x, y, z;
    };
    constexpr Cell STEPS[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};

    Vec3 middle = math::v3(std::floor(origin.x) + 0.5, std::floor(origin.y + 0.5) + 0.5, std::floor(origin.z) + 0.5);
    auto centre = [&](Cell c) { return math::add(middle, math::v3(c.x, c.y, c.z)); };

    std::vector<Vec3>            puffs;
    std::vector<Cell>            reached{{0, 0, 0}};
    std::set<std::array<int, 3>> seen{{0, 0, 0}};
    for (size_t i = 0; i < reached.size(); ++i) {
        Cell c = reached[i];
        // every fourth block: a puff is 2.5 blocks wide
        if ((c.x & 1) == (c.y & 1) && (c.y & 1) == (c.z & 1)) puffs.push_back(centre(c));
        for (auto const& step : STEPS) {
            Cell   n{c.x + step.x, c.y + step.y, c.z + step.z};
            double far = (double)(n.x * n.x + n.z * n.z) / (RADIUS * RADIUS) + (double)(n.y * n.y) / (HEIGHT * HEIGHT);
            if (far > 1 || seen.contains({n.x, n.y, n.z}) || isLineBlocked(dimension, centre(c), centre(n))) continue;
            seen.insert({n.x, n.y, n.z});
            reached.push_back(n);
        }
    }
    return puffs;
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

            // Render visual effects (particles)
            if (state->elapsedTicks % 5 == 0) {
                // Every flame is a packet to every player: this is already 350 per second.
                auto players = playersInDimension(opts.dimension);
                for (auto const& column : state->columns) {
                    for (int i = 0; i < 3; ++i) {
                        double dx = 0.5 + (math::random() - 0.5) * 0.8, dz = 0.5 + (math::random() - 0.5) * 0.8;
                        double y  = column.flames[dx >= 0.5][dz >= 0.5];
                        spawnParticleFor(players, "minecraft:basic_flame_particle", math::v3(column.x + dx, y, column.z + dz));
                    }
                }
            }

            // Handle damage
            if (state->elapsedTicks >= state->nextDamageTick) {
                burnPlayers(opts, state->columns);
                state->nextDamageTick += opts.damageInterval;
            }

            state->elapsedTicks++;
        },
        1
    );
    gRunning.insert(state->taskId);
}

void createSmoke(int dimension, Vec3 const& origin, int duration) {
    constexpr int GROW  = 10; // ticks until it has its full size
    constexpr int CYCLE = 20; // ticks a smoke_cloud emitter runs
    constexpr int FADE  = 50; // ticks the last puffs need to go

    auto puffs   = std::make_shared<std::vector<Vec3> const>(smokePuffs(dimension, origin));
    auto elapsed = std::make_shared<int>(0);
    // Sent again and again instead of once with a long life: a player who was far away or joins late must see it too, and it
    // is gone soon after clearAll().
    TaskId task = scheduler().runInterval([dimension, puffs, elapsed] {
        auto players = playersInDimension(dimension);
        for (size_t i = 0; i < puffs->size(); ++i) {
            int age = *elapsed - (int)(i * GROW / puffs->size());
            if (age < 0 || age % CYCLE != 0) continue;
            for (int k = age == 0 ? 3 : 1; k > 0; --k) spawnParticleFor(players, "xblockfire:smoke_cloud", (*puffs)[i]); // dense at once
        }
        ++*elapsed;
    });
    gRunning.insert(task);
    scheduler().runTimeout([task] { stop(task); }, duration - FADE);
}

void clearAll() {
    for (auto task : gRunning) scheduler().clearRun(task);
    gRunning.clear();
}

} // namespace xbf::game::AreaEffectSystem
