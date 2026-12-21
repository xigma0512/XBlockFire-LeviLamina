#pragma once

#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

namespace xbf::game {

// modules/core/c4state/states/Planting.ts
class C4PlantingState : public IC4StateHandler {
public:
    explicit C4PlantingState(PlayerId source) : mSource(source) {}

    [[nodiscard]] C4StateEnum stateTag() const override { return C4StateEnum::Planting; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    static constexpr int PLANTING_TIME = 70; // ticks: 3.5 s, same as use_duration in items/c4.json

    PlayerId       mSource;
    int            mCurrentTime = PLANTING_TIME; // ticks left
    SubscriptionId mCompleteSub = 0;
    SubscriptionId mStopSub     = 0;
};

} // namespace xbf::game
