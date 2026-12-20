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
    PlayerId       mSource;
    int            mCurrentTime = 4 * 20; // C4_PLANTING_TIME
    SubscriptionId mCompleteSub = 0;
    SubscriptionId mStopSub     = 0;
};

} // namespace xbf::game
