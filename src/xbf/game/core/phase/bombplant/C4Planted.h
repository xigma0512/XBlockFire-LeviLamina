#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/ui/hud/views/ActionView.h"

namespace xbf::game {

// modules/core/gamephase/bombplant/C4Planted.ts
class C4PlantedPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return BombPlantPhaseEnum::C4Planted; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override {}

private:
    void checkGameover();

    ActionView mHud;
    int        mCurrentTick = BombPlantConfig::C4_PLANTED_TIME;
};

} // namespace xbf::game
