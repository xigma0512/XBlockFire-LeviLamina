#pragma once

#include "xbf/game/core/bots/BotFight.h"
#include "xbf/game/core/bots/BotWalk.h"
#include "xbf/game/core/bots/NavGraph.h"

#include "mc/deps/core/math/Vec3.h"

#include <cstdint>
#include <functional>
#include <span>

class Player;

namespace xbf::game {

// Where one bot goes while an enemy is in sight: a few steps to the side and back, or behind something. Only on the
// navigation graph, without drops, and not far from where the fight began.
class BotMoves {
public:
    using MayGo = std::function<bool(int node)>; // no fire, no teammate

    // Every tick of a fight, unless it hides. Decides by the scene whether it walks or stands.
    void update(Player& bot, BotFight::Footing const& footing, NavGraph const& graph, MayGo const& mayGo);
    [[nodiscard]] bool isWalking() const { return mWalks; }
    [[nodiscard]] std::span<int const> steps() const { return mSteps.steps(); } // nodes it goes to
    [[nodiscard]] bool wantsToCrouch() const { return mCrouches; }

    // Looks for a place near by where the enemy does not see it. True: it goes there and hides, for so many ticks at
    // most. Costs some rays.
    bool hide(Player& bot, Vec3 const& enemyEyes, int ticks, NavGraph const& graph, MayGo const& mayGo);
    [[nodiscard]] bool isHiding() const;
    // Every tick while it hides. True: it is there.
    bool goOnHiding(Player& bot, NavGraph const& graph);

    // Out of sight, or something else to do. Forgets the steps.
    void stop(Player& bot);
    // It has gone somewhere else on purpose: the next fight begins there.
    void moveOn(Player& bot);

private:
    bool stepAside(Player& bot, BotFight::Footing const& footing, NavGraph const& graph, MayGo const& mayGo);

    BotWalk       mSteps;
    Vec3          mAnchor{0, 0, 0}; // where the fight began
    std::uint64_t mLast      = 0;   // tick of the last update; 0: no fight
    std::uint64_t mUntil     = 0;   // then it decides anew
    std::uint64_t mHidesTo   = 0;
    int           mSide      = 1;
    bool          mWalks     = false;
    bool          mCrouches  = false;
};

} // namespace xbf::game
