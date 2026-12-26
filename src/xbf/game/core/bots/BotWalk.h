#pragma once

#include "xbf/game/core/bots/NavGraph.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

class Player;

namespace xbf::game {

// Takes one bot along the navigation graph.
class BotWalk {
public:
    // Finds the way. False: there is none, or the graph does not know one of the two places yet.
    bool start(Player& bot, NavGraph const& graph, int target, NavGraph::Crowd const& crowd = {});
    // Along these nodes, each of them next to the one before.
    void start(Player& bot, std::vector<int> path);
    // Counts the bot at the nodes it still goes past, and next to them.
    void addTo(NavGraph::Crowd& crowd, NavGraph const& graph) const;
    // Every tick while it shall walk. The way ends when it has arrived, or when the bot got stuck: without jumps at once.
    void update(Player& bot, NavGraph const& graph, bool jumps = true);
    // Stands still. The way is kept for the next update(); forget() drops it.
    void pause(Player& bot);
    void forget(Player& bot);

    [[nodiscard]] bool isOnTheWay() const { return mNext < mPath.size(); }
    [[nodiscard]] bool isWalking() const { return mWalking; }
    [[nodiscard]] std::span<int const> steps() const { return std::span(mPath).subspan(std::min(mNext, mPath.size())); } // still to go
    // It goes past one of these nodes in the next steps. They are sorted.
    [[nodiscard]] bool isAbout(std::vector<int> const& nodes) const;
    // A place some steps further on, to look at. Feet.
    [[nodiscard]] std::optional<Vec3> ahead(NavGraph const& graph) const;

private:
    std::vector<int> mPath;
    std::size_t      mNext    = 0;
    int              mSlow    = 0; // ticks without getting nearer to the next node
    double           mNearest = 0; // distance to it
    double           mPace    = 1;
    bool             mWalking = false;
};

} // namespace xbf::game
