#pragma once

#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

namespace xbf::game {

// modules/core/c4state/states/Idle.ts
class C4IdleState : public IC4StateHandler {
public:
    [[nodiscard]] C4StateEnum stateTag() const override { return C4StateEnum::Idle; }

    void on_entry() override;
    void on_running() override {}
    void on_exit() override;

private:
    SubscriptionId mItemUseSub    = 0;
    SubscriptionId mActorSpawnSub = 0;
};

} // namespace xbf::game
