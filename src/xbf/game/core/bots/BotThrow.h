#pragma once

#include "mc/deps/core/math/Vec3.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class Player;

namespace xbf::game {

// Throws one grenade for one bot: takes it in the hand, tries some angles and lets go. The bot has to stand still while
// isBusy().
class BotThrow {
public:
    // `within`: how far from the target it may end up.
    void start(Player& bot, std::string const& productId, Vec3 const& target, double within);
    // Every tick while it is busy.
    void update(Player& bot);
    // Does not throw it after all. One that it has let go of flies on.
    void stop(Player& bot);

    [[nodiscard]] bool isBusy() const { return mStep != Step::Idle; }
    // Let go, but it is still in the hand: for the next ticks nothing else may be taken in the hand.
    [[nodiscard]] bool isLettingGo() const { return mStep == Step::LettingGo; }
    // A flashbang of its own that is about to go off there: better not to look.
    [[nodiscard]] std::optional<Vec3> flash() const;
    // Its own grenade is about to explode or burn there: better not to go on.
    [[nodiscard]] bool awaitsBlast() const;
    // Whether the last start() ended in a throw.
    [[nodiscard]] bool hasThrown() const { return mHasThrown; }

private:
    enum class Step { Idle, Aiming, Holding, LettingGo };

    // Tries the next angles. False: it has tried all of them.
    bool tryNext(Player& bot);
    void tryOne(Player& bot);

    Step                mStep = Step::Idle;
    std::string         mProduct;
    Vec3                mTarget{0, 0, 0}, mFrom{0, 0, 0}; // from: the eyes
    double              mWithin = 0;
    std::vector<double> mAngles; // still to try, in degrees above the horizon
    double              mStride = 0;
    std::optional<Vec3> mView; // the best one until now
    double              mMiss = 0, mAngle = 0;
    int                 mFlies      = 0; // ticks until it goes off there
    std::uint64_t       mUntil      = 0; // tick
    std::uint64_t       mFlashEnd = 0, mBlastEnd = 0;
    bool                mHasThrown  = false;
};

} // namespace xbf::game
