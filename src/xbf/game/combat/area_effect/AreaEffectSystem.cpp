#include "xbf/game/combat/area_effect/AreaEffectSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <set>
#include <vector>

namespace xbf::game::AreaEffectSystem {

namespace {
std::set<TaskId> gRunning;

void stop(TaskId task) {
    scheduler().clearRun(task);
    gRunning.erase(task);
}

void applyDamageToPlayers(FireAreaOptions const& options) {
    for (auto* player : MemberManager::getPlayers({.is_alive = true})) {
        Vec3   loc = location(*player);
        double dx  = loc.x - options.origin.x;
        double dz  = loc.z - options.origin.z;
        double dy  = loc.y - options.origin.y;

        // Damage applies if within the radius and within y +/- 3 cylinder
        if (dx * dx + dz * dz <= options.radius * options.radius && dy >= -3 && dy <= 3) {
            applyAreaDamage(*player, options.damagePerTick, options.sourcePlayer, options.weapon);
        }
    }
}

struct FireAreaState {
    FireAreaOptions   options;
    std::vector<Vec3> validSurfaces;
    int               elapsedTicks   = 0;
    int               nextDamageTick = 0;
    TaskId            taskId         = kNoTask;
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

    int  maxR   = (int)std::ceil(options.radius);
    Vec3 origin = options.origin;
    int  floorY = (int)std::floor(origin.y);

    // Pre-calculate all valid top surfaces within the cylinder
    if (auto* region = blockSource(options.dimension)) {
        for (int dx = -maxR; dx <= maxR; ++dx) {
            for (int dz = -maxR; dz <= maxR; ++dz) {
                if (dx * dx + dz * dz > options.radius * options.radius) continue;

                int x = (int)std::floor(origin.x) + dx;
                int z = (int)std::floor(origin.z) + dz;

                bool bestFound = false;
                Vec3 bestSurface{};
                double minDiff = std::numeric_limits<double>::infinity();

                for (int dy = 3; dy >= -3; --dy) {
                    int y = floorY + dy;
                    auto const& block      = region->getBlock(BlockPos{x, y, z});
                    auto const& blockAbove = region->getBlock(BlockPos{x, y + 1, z});

                    if (!block.isAir() && blockAbove.isAir()) {
                        if ((y + 1) <= origin.y + 3 && (y + 1) >= origin.y - 3) {
                            double diff = std::abs((y + 1) - (double)origin.y);
                            if (diff < minDiff) {
                                minDiff     = diff;
                                bestSurface = Vec3{(float)x + 0.5f, (float)(y + 1), (float)z + 0.5f};
                                bestFound   = true;
                            }
                        }
                    }
                }

                if (bestFound) state->validSurfaces.push_back(bestSurface);
            }
        }
    }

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
                for (auto const& surface : state->validSurfaces) {
                    for (int i = 0; i < 3; ++i) {
                        double x = surface.x + (math::random() - 0.5) * 0.8, z = surface.z + (math::random() - 0.5) * 0.8;
                        spawnParticleFor(players, "minecraft:basic_flame_particle", math::v3(x, surface.y, z));
                    }
                }
            }

            // Handle damage
            if (state->elapsedTicks >= state->nextDamageTick) {
                applyDamageToPlayers(opts);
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
