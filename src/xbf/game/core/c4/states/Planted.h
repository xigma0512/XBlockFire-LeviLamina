#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

#include "mc/deps/core/math/Vec3.h"

#include <map>

namespace xbf::game {

// modules/core/c4state/states/Planted.ts
class C4PlantedState : public IC4StateHandler {
public:
    // `position` = DimensionLocation (dimension id + location).
    C4PlantedState(int dimension, Vec3 const& position) : mDimension(dimension), mPosition(position) {}

    [[nodiscard]] C4StateEnum           stateTag() const override { return C4StateEnum::Planted; }
    [[nodiscard]] std::optional<ActorId> entityId() const override { return mEntity; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    struct Defusing {
        TaskId         task = kNoTask;
        SubscriptionId stop = 0;
    };

    void startDefusingProgress(PlayerId source);
    void stopDefusingProgress(PlayerId source);
    void stopAllDefusingProgress();

    int                    mDimension;
    Vec3                   mPosition;
    std::optional<ActorId> mEntity;
    int                    mCurrentTick = 50 * 20; // COUNTDOWN_TIME

    SubscriptionId mItemUseSub     = 0;
    SubscriptionId mCompleteUseSub = 0;

    std::map<PlayerId, Defusing> mDefusing;
};

} // namespace xbf::game
