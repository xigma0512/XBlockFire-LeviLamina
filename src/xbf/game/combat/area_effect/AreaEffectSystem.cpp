#include "xbf/game/combat/area_effect/AreaEffectSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/media/Sound.h"

#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"

#include <cmath>
#include <limits>
#include <memory>
#include <vector>

namespace xbf::game::AreaEffectSystem {

namespace {
constexpr const char* PLAYER_HURT_SOUND_ID = "game.player.hurt";

void applyDamage(Player& player, double damage, std::optional<PlayerId> attacker, std::string const& weapon) {
    if (auto* source = attacker ? findPlayer(*attacker) : nullptr) MatchStats::addDamage(*source, player, damage);
    double current = currentHealth(player);
    if (current - damage > 0) {
        setHealth(player, (float)(current - damage));
    } else {
        std::optional<ActorId> attackerId;
        if (attacker) attackerId = *attacker;
        gameEvents::playerDied().emit(PlayerDiedEvent{idOf(player), attackerId, false, weapon});
    }

    xbf::applyDamage(player, 0.001f, DamageCause::Override);
    Sound::playTo(PLAYER_HURT_SOUND_ID, player);
}

void applyDamageToPlayers(FireAreaOptions const& options) {
    std::vector<PlayerId> ids;
    for (auto* player : MemberManager::getPlayers({.is_alive = true})) ids.push_back(idOf(*player));

    for (PlayerId id : ids) {
        auto* player = findPlayer(id);
        if (!player) continue;

        Vec3   loc = location(*player);
        double dx  = loc.x - options.origin.x;
        double dz  = loc.z - options.origin.z;
        double dy  = loc.y - options.origin.y;

        // Damage applies if within the radius and within y +/- 3 cylinder
        if (dx * dx + dz * dz <= options.radius * options.radius && dy >= -3 && dy <= 3) {
            applyDamage(*player, options.damagePerTick, options.sourcePlayer, options.weapon);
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
                scheduler().clearRun(state->taskId);
                return;
            }

            // Render visual effects (particles)
            if (state->elapsedTicks % 5 == 0) {
                for (auto const& surface : state->validSurfaces) {
                    double randomOffsetX = (math::random() - 0.5) * 0.8;
                    double randomOffsetZ = (math::random() - 0.5) * 0.8;

                    for (int i = 0; i < 10; ++i) {
                        spawnParticle(
                            opts.dimension,
                            "minecraft:basic_flame_particle",
                            math::v3(surface.x + randomOffsetX, surface.y, surface.z + randomOffsetZ)
                        );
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
}

} // namespace xbf::game::AreaEffectSystem
