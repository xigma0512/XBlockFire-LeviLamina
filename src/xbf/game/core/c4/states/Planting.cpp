#include "xbf/game/core/c4/states/Planting.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/c4/states/Planted.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Format.h"

#include "mc/world/actor/player/Player.h"

#include <string_view>

namespace xbf::game {

namespace {

constexpr const char* C4_ITEM_ID       = "xblockfire:c4";
constexpr int         C4_PLANTING_TIME = 70; // 3.5 s, same as use_duration in items/c4.json

constexpr const char* C4_PLANTED_SOUND_ID          = "xblockfire.c4_planted";
constexpr const char* PLANTING_SELF_SOUND_ID       = "xblockfire.planting.self";
constexpr const char* PLANTING_BROADCAST_SOUND_ID  = "xblockfire.planting.broadcast";

void playPlantingSound(Player& source) {
    auto sourceName = nameOf(source);
    std::vector<Player*> players;
    for (auto* p : allPlayers()) {
        if (nameOf(*p) != sourceName) players.push_back(p);
    }
    Sound::playTo(PLANTING_BROADCAST_SOUND_ID, players, SoundOptions{.volume = 3, .location = location(source)});
    Sound::playTo(PLANTING_SELF_SOUND_ID, source);
}

} // namespace

void C4PlantingState::on_entry() {
    mCompleteSub = events::itemCompleteUse().subscribe([this](Player& source, ItemStack const& item, int) {
        if (typeOf(item) != C4_ITEM_ID) return;
        if (idOf(source) != mSource) return;

        auto phaseId = PhaseManager::getPhase().phaseId();
        if (phaseId != BombPlantPhaseEnum::Action && phaseId != BombPlantPhaseEnum::RoundEnd) return;

        if (phaseId == BombPlantPhaseEnum::Action) MatchStats::addPlant(source);
        clearItemType(source, C4_ITEM_ID); // clear @s xblockfire:c4
        Sound::playTo(C4_PLANTED_SOUND_ID, MemberManager::getPlayers());

        int  dimension = dimensionOf(source);
        Vec3 loc       = location(source);
        // `this` is destroyed (deferred) by the swap: nothing below touches members.
        C4Manager::updateState(std::make_unique<C4PlantedState>(dimension, loc));
    });

    mStopSub = events::itemStopUse().subscribe([this](Player& source, ItemStack const& item, int) {
        if (isEmpty(item) || typeOf(item) != C4_ITEM_ID) return;
        if (idOf(source) != mSource) return;

        C4Manager::updateState(std::make_unique<C4IdleState>());

        stopSound(source, PLANTING_SELF_SOUND_ID);
    });

    if (auto* source = findPlayer(mSource)) playPlantingSound(*source);
}

void C4PlantingState::on_running() {
    auto* source = findPlayer(mSource);
    if (!source) {
        // PORT-FIX: the planter left without an itemStopUse reaching us: drop back to Idle instead of ticking forever.
        C4Manager::updateState(std::make_unique<C4IdleState>());
        return;
    }
    std::string progress = progressBar(C4_PLANTING_TIME, mCurrentTime--, 30);
    HudDriver::pushActionbar(*source, progress, 2);
}

void C4PlantingState::on_exit() {
    if (mCompleteSub) events::itemCompleteUse().unsubscribe(mCompleteSub);
    if (mStopSub) events::itemStopUse().unsubscribe(mStopSub);
    mCompleteSub = mStopSub = 0;
}

} // namespace xbf::game
