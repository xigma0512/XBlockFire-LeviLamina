#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/ui/hud/views/ActionView.h"

namespace xbf::game {

// modules/core/gamephase/bombplant/Buying.ts
class BuyingPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return BombPlantPhaseEnum::Buying; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void transitions();

    ActionView mHud;
    int        mCurrentTick = BombPlantConfig::BUYING_TIME;
};

} // namespace xbf::game
