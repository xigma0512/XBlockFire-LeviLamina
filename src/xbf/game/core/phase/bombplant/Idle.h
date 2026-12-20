#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/ui/hud/views/WaitingView.h"

namespace xbf::game {

// modules/core/gamephase/bombplant/Idle.ts
class IdlePhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return BombPlantPhaseEnum::Idle; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void transitions();

    WaitingView mHud;
    int         mCurrentTick = BombPlantConfig::IDLE_TIME;
};

} // namespace xbf::game
