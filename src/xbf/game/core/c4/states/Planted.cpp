#include "xbf/game/core/c4/states/Planted.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/explosion/ExplosionSystem.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Format.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <memory>
#include <string>

namespace xbf::game {

namespace {

constexpr const char* DEFUSER_ITEM_ID        = "xblockfire:defuser";
constexpr const char* PLANTED_C4_ENTITY_ID   = "xblockfire:planted_c4";
constexpr double      DEFUSE_RANGE           = 1.5;
constexpr int         DEFUSING_TIME          = 5 * 20; // same as use_duration in items/defuser.json
constexpr int         COUNTDOWN_TIME         = 50 * 20;
constexpr const char* C4_BEEP_SOUND_ID       = "xblockfire.c4_beep";
constexpr const char* C4_EXPLOSION_SOUND_ID  = "xblockfire.c4_explosion";
constexpr const char* C4_DEFUSED_SOUND_ID    = "xblockfire.c4_defused";
constexpr const char* C4_DEFUSING_SOUND_ID   = "xblockfire.defusing";

bool canDefuseC4(Actor* c4Entity, Player& player) {
    if (!c4Entity || !isValid(c4Entity)) return false;

    double distance = xbf::math::distance(location(player), location(*c4Entity));
    if (distance > DEFUSE_RANGE) {
        PlayerId id = idOf(player);
        scheduler().run([id] {
            if (auto* p = findPlayer(id)) {
                HudDriver::pushActionbar(*p, cat(FC::Red, L::translate("c4.defuse.no_range")), 40, "c4_status");
            }
        });
        return false;
    }

    return true;
}

} // namespace

void C4PlantedState::on_entry() {
    mItemUseSub = events::itemUse().subscribe([this](events::ItemUse& ev) {
        if (typeOf(ev.item) != DEFUSER_ITEM_ID) return;
        if (!MemberManager::includePlayer(ev.player)) return;

        Actor* entity = mEntity ? findActor(*mEntity) : nullptr;
        ev.cancel     = !canDefuseC4(entity, ev.player);

        if (!ev.cancel) {
            PlayerId id = idOf(ev.player);
            scheduler().run([id] {
                if (auto* p = findPlayer(id)) {
                    Sound::playAt(C4_DEFUSING_SOUND_ID, dimensionOf(*p), location(*p), 3);
                }
            });
            startDefusingProgress(id);
        }
    });

    mCompleteUseSub = events::itemCompleteUse().subscribe([](Player& source, ItemStack const& item, int) {
        if (typeOf(item) != DEFUSER_ITEM_ID) return;
        if (!MemberManager::includePlayer(source)) return;

        // defuseComplete(source)
        if (PhaseManager::getPhase().phaseId() == BombPlantPhaseEnum::C4Planted) {
            MatchStats::addDefuse(source);
            setVariable("round_winner", toString(TeamEnum::Defender));
            UiStateManager::setRoundEndMessage(TeamEnum::Defender);
            if (auto const& make = c4PhaseHooks().createRoundEndPhase) PhaseManager::updatePhase(make());
            else xbf::logger().error("C4: c4PhaseHooks().createRoundEndPhase is not set");
        }

        C4Manager::updateState(std::make_unique<C4IdleState>());

        Sound::playTo(C4_DEFUSED_SOUND_ID, MemberManager::getPlayers());
    });

    Actor* entity = spawnEntity(mDimension, PLANTED_C4_ENTITY_ID, mPosition);
    if (entity) mEntity = actorIdOf(*entity);
    else xbf::logger().error("C4: failed to spawn {}", PLANTED_C4_ENTITY_ID);

    if (PhaseManager::getPhase().phaseId() == BombPlantPhaseEnum::Action) {
        if (auto const& make = c4PhaseHooks().createC4PlantedPhase) PhaseManager::updatePhase(make());
        else xbf::logger().error("C4: c4PhaseHooks().createC4PlantedPhase is not set");
    }
}

void C4PlantedState::on_running() {
    int currentTick = mCurrentTick;

    // playC4Effect(currentTick, entity)
    Actor* entity = mEntity ? findActor(*mEntity) : nullptr;
    if (entity && !isValid(entity)) entity = nullptr; // killed or unloaded
    {
        double totalTime = COUNTDOWN_TIME;

        // The countdown bar that used to sit above the planted C4 (name tag) was removed on request; attackers
        // now see the C4 through walls instead (TeamXray extra targets).

        int soundPlayInterval;
        if (currentTick > totalTime * (1.0 / 2)) soundPlayInterval = 20;
        else if (currentTick > totalTime * (1.0 / 3)) soundPlayInterval = 10;
        else if (currentTick > totalTime * (1.0 / 6)) soundPlayInterval = 5;
        else soundPlayInterval = 3;

        Vec3 base = entity ? location(*entity) : mPosition;
        Vec3 loc  = xbf::math::add(base, Vec3{0, 0.3f, 0});

        // Defenders do not see the C4 through walls, so it is easier to locate: a red flash with each beep (faster as
        // the timer runs down) and a steady column of smoke. Both are depth tested, not visible through walls.
        if (currentTick % soundPlayInterval == 0) {
            Sound::playAt(C4_BEEP_SOUND_ID, mDimension, loc, 5);
            spawnParticle(mDimension, "xblockfire:c4_blink", loc);
        }
        if (currentTick % 3 == 0) spawnParticle(mDimension, "xblockfire:c4_smoke", loc);
    }

    mCurrentTick--;
    if (mCurrentTick <= 0) {
        // c4Explosion(entity)
        Vec3 loc = entity ? location(*entity) : mPosition;
        Sound::playAt(C4_EXPLOSION_SOUND_ID, mDimension, loc, 3);

        ExplosionSystemOptions options;
        options.dimension     = mDimension;
        options.location      = loc;
        options.radius        = 20;
        options.maxDamage     = 999;
        options.minDamage     = 40;
        options.weapon        = "c4";
        options.particleType  = "minecraft:huge_explosion_emitter";
        options.particleCount = 6;
        options.obstacleBlocked = false;
        ExplosionSystem::explode(options);

        // Not when the match is already over: its result stays on the screen.
        if (PhaseManager::getPhase().phaseId() == BombPlantPhaseEnum::C4Planted)
            UiStateManager::setRoundEndMessage(TeamEnum::Attacker);
        C4Manager::updateState(std::make_unique<C4IdleState>());
    }
}

void C4PlantedState::on_exit() {
    if (mItemUseSub) events::itemUse().unsubscribe(mItemUseSub);
    if (mCompleteUseSub) events::itemCompleteUse().unsubscribe(mCompleteUseSub);
    mItemUseSub = mCompleteUseSub = 0;

    // The state may end without an itemStopUse.
    stopAllDefusingProgress();

    if (mEntity) {
        if (auto* entity = findActor(*mEntity)) {
            if (isValid(entity)) removeEntity(*entity);
        }
    }
}

// displayDefusingProgress(source)
void C4PlantedState::startDefusingProgress(PlayerId source) {
    stopDefusingProgress(source); // never run two progress tasks for the same player

    auto currentTime = std::make_shared<int>(DEFUSING_TIME);
    TaskId task = scheduler().runInterval([this, source, currentTime] {
        auto* player = findPlayer(source);
        if (!player) {
            stopDefusingProgress(source);
            return;
        }
        std::string progress = progressBar(DEFUSING_TIME, (*currentTime)--, 30);
        HudDriver::pushActionbar(*player, progress, 2, "c4_status");
    });
    mDefusing[source].task = task;

    // The itemStopUse subscription is deferred one tick.
    scheduler().run([this, source, task] {
        auto it = mDefusing.find(source);
        if (it == mDefusing.end() || it->second.task != task) return;
        auto* player = findPlayer(source);
        if (!player || typeOf(*player->mItemInUse->mItem) != DEFUSER_ITEM_ID) { // released in the meantime
            stopDefusingProgress(source);
            return;
        }
        it->second.stop = events::itemStopUse().subscribe([this, source](Player& p, ItemStack const&, int) {
            if (idOf(p) != source) return;
            stopDefusingProgress(source);
        });
    });
}

void C4PlantedState::stopDefusingProgress(PlayerId source) {
    auto it = mDefusing.find(source);
    if (it == mDefusing.end()) return;
    auto entry = it->second;
    mDefusing.erase(it);
    if (entry.task != kNoTask) scheduler().clearRun(entry.task);
    if (entry.stop) events::itemStopUse().unsubscribe(entry.stop);
}

void C4PlantedState::stopAllDefusingProgress() {
    auto all = std::move(mDefusing);
    mDefusing.clear();
    for (auto& [id, entry] : all) {
        if (entry.task != kNoTask) scheduler().clearRun(entry.task);
        if (entry.stop) events::itemStopUse().unsubscribe(entry.stop);
    }
}

} // namespace xbf::game
