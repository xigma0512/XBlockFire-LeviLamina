#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

namespace xbf::game {

class BuyingPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return BombPlantPhaseEnum::Buying; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void attach(Room& room) override {
        IPhaseHandler::attach(room);
        mCurrentTick = BombPlantConfig::buyingTime(room.rules().bombPlant);
    }
    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void begin();
    void transitions();

    bool mBegun       = false; // false: waiting for the map to load
    int mCurrentTick = 0;
};

} // namespace xbf::game
