#include "xbf/game/core/c4/states/Planting.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/c4/BombSite.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/c4/HoldToUse.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/c4/states/Planted.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game {

namespace {

constexpr const char* C4_PLANTED_SOUND_ID          = "xblockfire.c4_planted";
constexpr const char* PLANTING_SELF_SOUND_ID       = "xblockfire.planting.self";
constexpr const char* PLANTING_BROADCAST_SOUND_ID  = "xblockfire.planting.broadcast";

void playPlantingSound(Player& source) {
    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = source,
        .listeners = MemberManager::getPlayers(MemberManager::roomOf(source)),
        .self      = PLANTING_SELF_SOUND_ID,
        .world     = PLANTING_BROADCAST_SOUND_ID,
        .location  = location(source),
        .options   = SoundOptions{.volume = 5},
    });
}

// It lasts almost as long as the planting: nobody may go on hearing it after an interruption.
void stopPlantingSound(Room& room, Player* source) {
    if (source) Sound::stopOwn(PLANTING_SELF_SOUND_ID, *source, room.players());
    for (auto* listener : room.present()) stopSound(*listener, PLANTING_BROADCAST_SOUND_ID);
}

// How far the player may come from the start: with a high ping they stop late.
constexpr double MAX_DRIFT = 2.5;

} // namespace

bool isOverBombSite(Player& player) { return isBombSite(dimensionOf(player), location(player)); }

bool C4PlantingState::isPhaseForPlanting(Room& room) {
    auto phaseId = room.phases().getPhase().phaseId();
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
    if (!source || !MemberManager::isFighting(*source) || !HoldToUse::isHolding(*source, ItemIds::C4) || !isPhaseForPlanting(room())
        || xbf::math::distance(location(*source), mStart) > MAX_DRIFT) {
        room().c4().updateState(std::make_unique<C4IdleState>());
        return;
    }
    if (--mTicksLeft <= 0) complete(*source);
}

void C4PlantingState::on_exit() {
    HoldToUse::stop(mSource);
    stopPlantingSound(room(), findPlayer(mSource)); // here: a death or a new round ends the state from outside
}

void C4PlantingState::complete(Player& source) {
    // Not when the round has just been decided.
    if (room().phases().getPhase().phaseId() == BombPlantPhaseEnum::Action && !room().phases().isPhaseTransitioning()) {
        room().stats().addPlant(source);
        gameEvents::c4Planted().emit(source);
    }
    clearItemType(source, ItemIds::C4);
    Sound::playTo(C4_PLANTED_SOUND_ID, room().players());
    room().c4().updateState(
        std::make_unique<C4PlantedState>(dimensionOf(source), isOverBombSite(source) ? location(source) : mStart)
    );
}

} // namespace xbf::game
