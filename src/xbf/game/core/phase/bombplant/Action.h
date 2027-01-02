#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

namespace xbf::game {

class ActionPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return BombPlantPhaseEnum::Action; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void attach(Room& room) override {
        IPhaseHandler::attach(room);
        mCurrentTick = BombPlantConfig::roundTime(room.rules().bombPlant);
    }
    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void transitions();

    int mCurrentTick = 0;
};

} // namespace xbf::game
