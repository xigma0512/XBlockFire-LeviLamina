#pragma once

#include "xbf/api/Server.h"
#include "xbf/api/Signal.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

#include "mc/deps/core/math/Vec3.h"

#include <memory>
#include <optional>

namespace xbf::game {

class C4DroppedState : public IC4StateHandler {
public:
    // Thrown away by a player, a little ahead and in an arc like any item.
    static std::unique_ptr<C4DroppedState> thrownBy(Player& player);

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
    void                  pickUpByClick(Player& player);
    void                  pickUpByTouch(Actor& c4);
    [[nodiscard]] Player* touching(Actor& c4) const; // the nearest who may have it
    void                  pickedUp(Player& player);

    Vec3                    mLocation;
    std::optional<Vec3>     mSpot;
    std::optional<Vec3>     mVelocity;
    std::optional<ActorId>  mEntity;
    std::optional<PlayerId> mThrower; // until they have been clear of it: it would come back to them at once
    SubscriptionId          mAttackSub = 0;
};

} // namespace xbf::game
