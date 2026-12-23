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
#include "xbf/game/core/phase/bombplant/C4Planted.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Format.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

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
constexpr const char* C4_BEEP_SOUND_ID       = "xblockfire.c4_beep";
constexpr const char* C4_EXPLOSION_SOUND_ID  = "xblockfire.c4_explosion";
constexpr const char* C4_DEFUSED_SOUND_ID    = "xblockfire.c4_defused";
constexpr const char* C4_DEFUSING_SOUND_ID   = "xblockfire.defusing";

bool isLivingDefender(Player& player) {
    return MemberManager::isFighting(player) && MemberManager::getPlayerTeam(player) == TeamEnum::Defender;
}

bool canDefuse(Actor* c4Entity, Player& player) {
    return c4Entity && isLivingDefender(player) && dimensionOf(*c4Entity) == dimensionOf(player)
        && xbf::math::distance(location(player), location(*c4Entity)) <= DEFUSE_RANGE;
}

bool usesDefuser(Player& player) {
    auto const* used = itemInUse(player);
    return used && typeOf(*used) == DEFUSER_ITEM_ID;
}

} // namespace

void C4PlantedState::on_entry() {
    mItemUseSub = events::itemUse().subscribe([this](events::ItemUse& ev) {
        if (typeOf(ev.item) != DEFUSER_ITEM_ID) return;

        PlayerId id = idOf(ev.player);
        ev.cancel   = !canDefuse(c4(), ev.player);
        if (!ev.cancel) {
            scheduler().run([id] {
                if (auto* p = findPlayer(id)) {
                    Sound::playAt(C4_DEFUSING_SOUND_ID, dimensionOf(*p), location(*p), 3);
                }
            });
            startDefusing(id);
            return;
        }
        char const* reason = isLivingDefender(ev.player) ? "c4.defuse.no_range" : "c4.defuse.not_defender";
        scheduler().run([id, reason] {
            if (auto* p = findPlayer(id)) {
                HudDriver::pushActionbar(*p, cat(FC::Red, L::translate(reason)), 40, "c4_status");
            }
        });
    });

    mCompleteUseSub = events::itemCompleteUse().subscribe([this](Player& source, ItemStack const& item, int) {
        if (typeOf(item) != DEFUSER_ITEM_ID) return;
        if (!mDefusing.contains(idOf(source)) || !canDefuse(c4(), source)) return;

        auto phaseId = PhaseManager::getPhase().phaseId();
        if (phaseId == BombPlantPhaseEnum::Action) return; // the round does not know of this C4 yet
        // Not when the round has just been decided: then the C4 is only removed.
        if (phaseId == BombPlantPhaseEnum::C4Planted && !PhaseManager::isPhaseTransitioning()) {
            MatchStats::addDefuse(source);
            endRound(TeamEnum::Defender);
        }

        C4Manager::updateState(std::make_unique<C4IdleState>());

        Sound::playTo(C4_DEFUSED_SOUND_ID, MemberManager::getPlayers());
    });

    Actor* entity = spawnEntity(mDimension, PLANTED_C4_ENTITY_ID, mPosition);
    if (entity) mEntity = actorIdOf(*entity);
    else xbf::logger().error("C4: failed to spawn {}", PLANTED_C4_ENTITY_ID);

    if (PhaseManager::getPhase().phaseId() == BombPlantPhaseEnum::Action) {
        PhaseManager::updatePhase(std::make_unique<C4PlantedPhase>());
    }
}

void C4PlantedState::on_running() {
    Actor* entity = c4();
    Vec3   loc    = entity ? location(*entity) : mPosition;

    constexpr double TOTAL = BombPlantConfig::C4_PLANTED_TIME;

    int beepInterval = 3;
    if (mCurrentTick > TOTAL / 2) beepInterval = 20;
    else if (mCurrentTick > TOTAL / 3) beepInterval = 10;
    else if (mCurrentTick > TOTAL / 6) beepInterval = 5;

    // Defenders do not see the C4 through walls, so it is easier to locate: a red flash with each beep (faster as
    // the timer runs down) and a steady column of smoke. Both are depth tested, not visible through walls.
    Vec3 top = xbf::math::add(loc, Vec3{0, 0.3f, 0});
    if (mCurrentTick % beepInterval == 0) {
        Sound::playAt(C4_BEEP_SOUND_ID, mDimension, top, 5);
        spawnParticle(mDimension, "xblockfire:c4_blink", top);
    }
    if (mCurrentTick % 3 == 0) spawnParticle(mDimension, "xblockfire:c4_smoke", top);

    mCurrentTick--;
    if (mCurrentTick <= 0) {
        Sound::playAt(C4_EXPLOSION_SOUND_ID, mDimension, loc, 3);

        ExplosionSystemOptions options;
        options.dimension     = mDimension;
        options.location      = loc;
        options.radius        = 20;
        options.maxDamage     = 999;
        options.minDamage     = 40;
        options.weapon        = "c4";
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

    for (auto const& [id, task] : mDefusing) scheduler().clearRun(task);
    mDefusing.clear();

    if (mEntity) {
        if (auto* entity = findActor(*mEntity)) {
            if (isValid(entity)) removeEntity(*entity);
        }
    }
}

Actor* C4PlantedState::c4() const {
    Actor* entity = mEntity ? findActor(*mEntity) : nullptr;
    return entity && isValid(entity) ? entity : nullptr; // killed or unloaded
}

void C4PlantedState::startDefusing(PlayerId source) {
    stopDefusing(source); // never run two progress tasks for the same player

    mDefusing[source] = scheduler().runInterval([this, source, ticksLeft = DEFUSING_TIME]() mutable {
        auto* player   = findPlayer(source);
        bool  defusing = player && usesDefuser(*player); // false: released, or another item in hand
        if (defusing && canDefuse(c4(), *player)) {
            HudDriver::pushActionbar(*player, progressBar(DEFUSING_TIME, ticksLeft--, 30), 2, "c4_status");
            return;
        }
        stopDefusing(source);
        if (!defusing) return;
        if (isLivingDefender(*player)) {
            HudDriver::pushActionbar(*player, cat(FC::Red, L::translate("c4.defuse.interrupted")), 40, "c4_status");
        }
        stopUsingItem(*player);
    });
}

void C4PlantedState::stopDefusing(PlayerId source) {
    auto it = mDefusing.find(source);
    if (it == mDefusing.end()) return;
    scheduler().clearRun(it->second);
    mDefusing.erase(it);
}

} // namespace xbf::game
