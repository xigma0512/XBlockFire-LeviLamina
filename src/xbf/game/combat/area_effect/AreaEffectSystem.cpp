#include "xbf/game/combat/area_effect/AreaEffectSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"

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
    TaskId task = scheduler().runInterval([dimension, origin] {
        for (int i = 0; i < 2; ++i) spawnParticle(dimension, "minecraft:huge_explosion_emitter", origin);
    });
    gRunning.insert(task);
    scheduler().runTimeout([task] { stop(task); }, duration);
}

void clearAll() {
    for (auto task : gRunning) scheduler().clearRun(task);
    gRunning.clear();
}

} // namespace xbf::game::AreaEffectSystem
