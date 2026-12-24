#pragma once

#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game {

class C4DroppedState : public IC4StateHandler {
public:
    // `spot`: where it is thrown to (DropScatter.h)
    explicit C4DroppedState(Vec3 const& location, std::optional<Vec3> const& spot = std::nullopt)
    : mLocation(location),
      mSpot(spot) {}

    [[nodiscard]] C4StateEnum           stateTag() const override { return C4StateEnum::Dropped; }
    [[nodiscard]] std::optional<ActorId> entityId() const override { return mEntity; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void attemptToPickup(Player& player);

    Vec3                   mLocation;
    std::optional<Vec3>    mSpot;
    std::optional<ActorId> mEntity;
    SubscriptionId         mAttackSub = 0;
};

} // namespace xbf::game
