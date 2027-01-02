#pragma once

#include "xbf/game/core/c4/IC4StateHandler.h"

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game {

// The column below the player's feet reaches a bomb site.
bool isOverBombSite(Player& player);

class C4PlantingState : public IC4StateHandler {
public:
    explicit C4PlantingState(PlayerId source) : mSource(source) {}

    // Not in the freeze time: the end of a planting lets the player walk.
    static bool isPhaseForPlanting(Room& room);

    [[nodiscard]] C4StateEnum stateTag() const override { return C4StateEnum::Planting; }
    [[nodiscard]] std::optional<C4Work> work() const override { return C4Work{mSource, mTicksLeft, PLANTING_TIME}; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void complete(Player& source);

    static constexpr int PLANTING_TIME = 70; // ticks: 3.5 s

    PlayerId mSource;
    Vec3     mStart;
    int      mTicksLeft = PLANTING_TIME;
};

} // namespace xbf::game
