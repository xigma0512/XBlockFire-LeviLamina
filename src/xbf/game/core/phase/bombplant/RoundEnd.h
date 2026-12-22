#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/player/TeamEnum.h"

namespace xbf::game {

class RoundEndPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return BombPlantPhaseEnum::RoundEnd; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override {}

private:
    void transitions();

    int mCurrentTick = BombPlantConfig::ROUND_END_TIME;
};

// Announces the winner and switches to the round-end phase, or to the end of the match.
void endRound(TeamEnum winner, bool matchOver = false);

} // namespace xbf::game
