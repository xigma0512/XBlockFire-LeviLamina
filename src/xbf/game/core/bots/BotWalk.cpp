#include "xbf/game/core/bots/BotWalk.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace xbf::game {

namespace {
constexpr double REACHED      = 0.35; // from the middle of the block
constexpr double SAME_FLOOR   = 1.3;  // up or down: a step or a jump
constexpr int    JUMP_AFTER   = 4;    // slow ticks: a step the bot cannot walk up
constexpr int    GIVE_UP      = 60;   // and the way is dropped
constexpr double UNKNOWN_FAR  = std::numeric_limits<double>::max();
constexpr double SCOPED       = 0.5;  // movement_modifier of the SSG 08; that of the AWP is unknown

// The client of a person walks slower while some triggers are held (measured: the engine does not do it to a bot).
double paceOf(Player& bot) {
    auto gun = isUsingItem(bot) ? ActorManager::getActor(mainhandItem(bot)) : nullptr;
    if (!gun) return 1;
    return gun->config.fire.releaseToFire ? SCOPED : gun->config.fire.walkWhenHeld;
}
} // namespace

bool BotWalk::start(Player& bot, NavGraph const& graph, int target, NavGraph::Crowd const& crowd) {
    forget(bot);
    auto from = graph.nearest(location(bot));
    if (!from) return false;
    mPath    = graph.findPath(*from, target, (std::uint32_t)(math::random() * 1e9), crowd);
    mNearest = UNKNOWN_FAR;
    return !mPath.empty();
}

void BotWalk::start(Player& bot, std::vector<int> path) {
    forget(bot);
    mPath    = std::move(path);
    mNearest = UNKNOWN_FAR;
}

void BotWalk::addTo(NavGraph::Crowd& crowd, NavGraph const& graph) const {
    crowd.resize(graph.nodes().size());
    std::vector<int> passed;
    for (std::size_t step = mNext; step < mPath.size(); ++step) {
        passed.push_back(mPath[step]);
        for (auto const& edge : graph.nodes()[mPath[step]].edges) passed.push_back(edge.to);
    }
    std::ranges::sort(passed);
    auto twice = std::ranges::unique(passed);
    passed.erase(twice.begin(), twice.end());
    for (int node : passed) ++crowd[node];
}

void BotWalk::update(Player& bot, NavGraph const& graph, bool jumps) {
    if (!isOnTheWay()) return;
    Vec3 feet     = location(bot);
    auto wayTo    = [&](std::size_t step) { return math::sub(graph.nodes()[mPath[step]].pos, feet); };
    auto distance = [&](std::size_t step) { return std::hypot(wayTo(step).x, wayTo(step).z); };

    while (distance(mNext) < REACHED && std::abs(wayTo(mNext).y) < SAME_FLOOR) {
        ++mNext;
        mNearest = UNKNOWN_FAR;
        mSlow    = 0;
        if (!isOnTheWay()) return pause(bot);
    }
    if (double left = distance(mNext); left < mNearest - 0.02) {
        mNearest = left;
        mSlow    = 0;
    } else if (++mSlow >= (jumps ? GIVE_UP : JUMP_AFTER)) {
        return forget(bot);
    }
    if (mSlow >= JUMP_AFTER && isOnGround(bot)) simulated::jump(bot);

    Vec3 target = graph.nodes()[mPath[mNext]].pos;
    // It would slow down before every node. Not where it falls further than a step: it would land behind the node.
    if (mNext + 1 < mPath.size() && wayTo(mNext).y > -SAME_FLOOR) {
        Vec3 way = wayTo(mNext);
        way.y    = 0;
        target   = math::add(target, math::scale(math::normalize(way), simulated::SLOWS_DOWN));
    }
    simulated::walkTo(bot, target, paceOf(bot));
    mWalking = true;
}

void BotWalk::pause(Player& bot) {
    if (mWalking) simulated::stopWalking(bot);
    mWalking = false;
}

void BotWalk::forget(Player& bot) {
    pause(bot);
    mPath.clear();
    mNext = 0;
    mSlow = 0;
}

bool BotWalk::isAbout(std::vector<int> const& nodes) const {
    constexpr std::size_t STEPS = 3;
    for (std::size_t step = mNext; step < std::min(mNext + STEPS, mPath.size()); ++step)
        if (std::ranges::binary_search(nodes, mPath[step])) return true;
    return false;
}

std::optional<Vec3> BotWalk::ahead(NavGraph const& graph) const {
    constexpr std::size_t STEPS = 5;
    if (!isOnTheWay()) return std::nullopt;
    return graph.nodes()[mPath[std::min(mNext + STEPS, mPath.size() - 1)]].pos;
}

} // namespace xbf::game
