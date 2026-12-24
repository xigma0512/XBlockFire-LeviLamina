#include "xbf/game/core/c4/states/Planting.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/HoldToUse.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/c4/states/Planted.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Format.h"

#include "mc/world/actor/player/Player.h"

#include <cmath>
#include <vector>

namespace xbf::game {

namespace {

constexpr const char* C4_PLANTED_SOUND_ID          = "xblockfire.c4_planted";
constexpr const char* PLANTING_SELF_SOUND_ID       = "xblockfire.planting.self";
constexpr const char* PLANTING_BROADCAST_SOUND_ID  = "xblockfire.planting.broadcast";

void playPlantingSound(Player& source) {
    auto sourceName = nameOf(source);
    std::vector<Player*> players;
    for (auto* p : allPlayers()) {
        if (nameOf(*p) != sourceName) players.push_back(p);
    }
    Sound::playTo(PLANTING_BROADCAST_SOUND_ID, players, SoundOptions{.volume = 5, .location = location(source)});
    Sound::playTo(PLANTING_SELF_SOUND_ID, source);
}

// How far the player may come from the start: with a high ping they stop late.
constexpr double MAX_DRIFT = 2.5;

} // namespace

bool isOverBombSite(Player& player) {
    int  dim = dimensionOf(player);
    Vec3 loc = location(player);
    int  x   = (int)std::floor(loc.x);
    int  z   = (int)std::floor(loc.z);
    for (double y = loc.y; y >= 0; y--)
        if (blockTypeAt(dim, BlockPos{x, (int)std::floor(y), z}) == "minecraft:redstone_block") return true;
    return false;
}

bool C4PlantingState::isPhaseForPlanting() {
    auto phaseId = PhaseManager::getPhase().phaseId();
    return phaseId == BombPlantPhaseEnum::Action || phaseId == BombPlantPhaseEnum::RoundEnd;
}

void C4PlantingState::on_entry() {
    auto* source = findPlayer(mSource);
    if (!source) return; // on_running() ends it
    mStart = location(*source);
    HoldToUse::start(*source);
    playPlantingSound(*source);
}

void C4PlantingState::on_running() {
    auto* source = findPlayer(mSource);
    if (!source || !MemberManager::isFighting(*source) || !HoldToUse::isHolding(*source, ItemIds::C4) || !isPhaseForPlanting()
        || xbf::math::distance(location(*source), mStart) > MAX_DRIFT) {
        if (source) stopSound(*source, PLANTING_SELF_SOUND_ID);
        C4Manager::updateState(std::make_unique<C4IdleState>());
        return;
    }
    if (--mTicksLeft <= 0) return complete(*source);
    gameEvents::playerHint().emit({*source, progressBar(PLANTING_TIME, mTicksLeft, 30), 2});
}

void C4PlantingState::on_exit() { HoldToUse::stop(mSource); }

void C4PlantingState::complete(Player& source) {
    // Not when the round has just been decided.
    if (PhaseManager::getPhase().phaseId() == BombPlantPhaseEnum::Action && !PhaseManager::isPhaseTransitioning()) {
        MatchStats::addPlant(source);
        gameEvents::c4Planted().emit(source);
    }
    clearItemType(source, ItemIds::C4);
    Sound::playTo(C4_PLANTED_SOUND_ID, MemberManager::getPlayers());
    C4Manager::updateState(
        std::make_unique<C4PlantedState>(dimensionOf(source), isOverBombSite(source) ? location(source) : mStart)
    );
}

} // namespace xbf::game
