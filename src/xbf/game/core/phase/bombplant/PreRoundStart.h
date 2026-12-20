#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"

namespace xbf::game {

// modules/core/gamephase/bombplant/PreRoundStart.ts (no HUD, currentTick -1)
class PreRoundStartPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return BombPlantPhaseEnum::PreRoundStart; }
    [[nodiscard]] int              currentTick() const override { return -1; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override {}

private:
    void transitions();
};

} // namespace xbf::game
