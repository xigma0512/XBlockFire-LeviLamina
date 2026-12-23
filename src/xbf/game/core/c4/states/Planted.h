#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

#include "mc/deps/core/math/Vec3.h"

#include <map>

namespace xbf::game {

class C4PlantedState : public IC4StateHandler {
public:
    C4PlantedState(int dimension, Vec3 const& position) : mDimension(dimension), mPosition(position) {}

    [[nodiscard]] C4StateEnum           stateTag() const override { return C4StateEnum::Planted; }
    [[nodiscard]] std::optional<ActorId> entityId() const override { return mEntity; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    Actor* c4() const; // nullptr when it is gone
    void   startDefusing(PlayerId source);
    void   stopDefusing(PlayerId source);

    int                    mDimension;
    Vec3                   mPosition;
    std::optional<ActorId> mEntity;
    int                    mCurrentTick = BombPlantConfig::C4_PLANTED_TIME;

    SubscriptionId mItemUseSub     = 0;
    SubscriptionId mCompleteUseSub = 0;

    // Everybody who is defusing: began next to this C4 and has not been interrupted since. The task checks that every tick.
    std::map<PlayerId, TaskId> mDefusing;
};

} // namespace xbf::game
