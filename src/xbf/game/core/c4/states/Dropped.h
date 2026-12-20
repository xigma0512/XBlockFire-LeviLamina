#pragma once

#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game {

// modules/core/c4state/states/Dropped.ts
class C4DroppedState : public IC4StateHandler {
public:
    explicit C4DroppedState(Vec3 const& location) : mLocation(location) {}

    [[nodiscard]] C4StateEnum           stateTag() const override { return C4StateEnum::Dropped; }
    [[nodiscard]] std::optional<ActorId> entityId() const override { return mEntity; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void attemptToPickup(Player& player);

    Vec3                   mLocation;
    std::optional<ActorId> mEntity;
    SubscriptionId         mAttackSub = 0;
};

} // namespace xbf::game
