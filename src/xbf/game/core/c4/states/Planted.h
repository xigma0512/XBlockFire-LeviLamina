#pragma once

#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game {

class C4PlantedState : public IC4StateHandler {
public:
    C4PlantedState(int dimension, Vec3 const& position) : mDimension(dimension), mPosition(position) {}

    [[nodiscard]] C4StateEnum           stateTag() const override { return C4StateEnum::Planted; }
    [[nodiscard]] std::optional<ActorId> entityId() const override { return mEntity; }
    [[nodiscard]] std::optional<C4Work> work() const override;

    void attach(Room& room) override {
        IC4StateHandler::attach(room);
        mFullTime = mCurrentTick = BombPlantConfig::c4Time(room.rules().bombPlant);
    }
    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    Actor* c4() const; // nullptr when it is gone
    bool   updateDefusing(); // true = defused: this state is over
    void   completeDefusing(Player& player);

    int                    mDimension;
    Vec3                   mPosition;
    std::optional<ActorId> mEntity;
    int                    mFullTime    = 0;
    int                    mCurrentTick = 0;

    SubscriptionId mItemUseSub = 0;

    std::optional<PlayerId> mDefuser; // one at a time, the others wait
    int                     mDefuseTicksLeft = 0;
};

} // namespace xbf::game
