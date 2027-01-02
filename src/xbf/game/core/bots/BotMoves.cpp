#include "xbf/game/player/MemberManager.h"
#include "xbf/game/core/bots/BotMoves.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace xbf::game {

namespace {
// How often it walks rather than stands, by how much of a spray still hits (Footing::steady). Standing it aims better.
constexpr double WALKS_NEAR = 0.7, WALKS_MIDDLE = 0.6, WALKS_FAR = 0.25;
constexpr double MIDDLE      = 0.5;  // of a spray
constexpr double WHEN_HURT   = 0.25; // more often
constexpr double IN_COVER    = 0.4;  // times as often behind something that hides its legs
constexpr double TURNS       = 0.65; // how often it goes back to the other side
constexpr double CROUCHES    = 0.5;  // how often, where that helps
constexpr double CROUCH_FROM = 0.85; // of a spray: when more of it hits, it stays quick
constexpr int    MAX_STEPS   = 4;    // blocks at once
constexpr double STRAYS      = 4;    // blocks from where the fight began
constexpr double STEP        = 0.6;  // no jumps and no drops
constexpr int    NEW_FIGHT   = 60;   // ticks after the last one
constexpr double HIDES_NEAR  = 6;    // blocks to walk
constexpr int    PLACES      = 12;   // it looks at to hide
constexpr double EYES        = 1.62;

std::uint64_t now() { return scheduler().currentTick(); }
int           between(int from, int to) { return from + (int)(math::random() * (to - from + 1)); }

Vec3 flat(Vec3 way) {
    way.y = 0;
    return math::normalize(way);
}
bool isLevel(Vec3 const& a, Vec3 const& b) { return std::abs(a.y - b.y) <= STEP; }

// Straight on from this node, as far as one can walk and come back.
std::vector<int> stepsTo(NavGraph const& graph, int node, Vec3 const& direction, int count, Vec3 const& anchor, BotMoves::MayGo const& mayGo) {
    constexpr double STRAIGHT = 0.7; // cosine
    std::vector<int> steps;
    while ((int)steps.size() < count) {
        Vec3 const& from = graph.nodes()[node].pos;
        int         best = -1;
        double      most = STRAIGHT;
        for (auto const& edge : graph.nodes()[node].edges) {
            Vec3 const& to       = graph.nodes()[edge.to].pos;
            double      straight = math::dot(flat(math::sub(to, from)), direction);
            if (straight <= most || !isLevel(from, to)) continue;
            if (math::distance(to, anchor) > std::max(STRAYS, math::distance(from, anchor)) || !mayGo(edge.to)) continue;
            best = edge.to;
            most = straight;
        }
        if (best < 0) break;
        steps.push_back(node = best);
    }
    return steps;
}
} // namespace

void BotMoves::update(Player& bot, BotFight::Footing const& footing, NavGraph const& graph, MayGo const& mayGo) {
    if (mLast == 0 || now() > mLast + NEW_FIGHT) mAnchor = location(bot);
    mLast = now();
    if (footing.stands) {
        mSteps.forget(bot);
        mWalks = mCrouches = false;
        mUntil             = 0;
        return;
    }
    if (mWalks) {
        if (mSteps.isOnTheWay()) return mSteps.update(bot, graph, false);
        mWalks = false;
    } else if (now() < mUntil) {
        return;
    }

    double walks = footing.steady >= 1 ? WALKS_NEAR : footing.steady >= MIDDLE ? WALKS_MIDDLE : WALKS_FAR;
    if (footing.isHurt) walks += WHEN_HURT;
    if (isLineBlocked(dimensionOf(bot), footing.enemyEyes, math::add(location(bot), math::v3(0, 0.6, 0)))) walks *= IN_COVER;
    if (math::random() < walks && stepAside(bot, footing, graph, mayGo)) {
        mWalks    = true;
        mCrouches = false;
        return mSteps.update(bot, graph, false);
    }
    mCrouches = footing.crouchHelps && footing.steady < CROUCH_FROM && !footing.isHurt && math::random() < CROUCHES;
    mUntil    = now() + (mCrouches ? between(24, 50) : between(6, 20));
}

bool BotMoves::stepAside(Player& bot, BotFight::Footing const& footing, NavGraph const& graph, MayGo const& mayGo) {
    auto node = graph.nearest(location(bot));
    if (!node) return false;
    Vec3 ahead = flat(math::sub(footing.enemyEyes, location(bot)));
    if (math::random() < TURNS) mSide = -mSide;
    for (int tries = 0; tries < 2; ++tries, mSide = -mSide) {
        Vec3 aside     = math::v3(-ahead.z * mSide, 0, ahead.x * mSide);
        Vec3 direction = flat(math::add(aside, math::scale(ahead, (math::random() - 0.5) * 0.8)));
        auto steps     = stepsTo(graph, *node, direction, between(1, MAX_STEPS), mAnchor, mayGo);
        if (steps.empty()) continue;
        Vec3 eyes = math::add(graph.nodes()[steps.back()].pos, math::v3(0, EYES, 0));
        int  dim  = dimensionOf(bot); // it does not run away from the fight
        if (isLineBlocked(dim, eyes, footing.enemyEyes) || AreaEffectSystem::isSmokeBetween(dim, eyes, footing.enemyEyes, MemberManager::roomOf(bot))) continue;
        mSteps.start(bot, std::move(steps));
        return true;
    }
    return false;
}

bool BotMoves::hide(Player& bot, Vec3 const& enemyEyes, int ticks, NavGraph const& graph, MayGo const& mayGo) {
    struct Place {
        int    node, previous; // index in `places`
        double cost;
    };
    auto start = graph.nearest(location(bot));
    if (!start) return false;
    // What it can reach in a few steps, in about this order.
    std::vector<Place> places{{*start, -1, 0}};
    for (int i = 0; i < (int)places.size(); ++i) {
        Place const from = places[i];
        for (auto const& edge : graph.nodes()[from.node].edges) {
            double cost = from.cost + edge.cost;
            if (cost > HIDES_NEAR || !isLevel(graph.nodes()[from.node].pos, graph.nodes()[edge.to].pos)) continue;
            if (std::ranges::contains(places, edge.to, &Place::node) || !mayGo(edge.to)) continue;
            places.push_back({edge.to, i, cost});
        }
    }
    std::vector<int> looks;
    for (int i = 0; i < PLACES && places.size() > 1; ++i) looks.push_back(between(1, (int)places.size() - 1));
    std::ranges::sort(looks, {}, [&](int i) { return places[i].cost; });
    for (int i : looks) {
        Vec3 const& feet = graph.nodes()[places[i].node].pos;
        auto        isSeen = [&](double height) { return !isLineBlocked(dimensionOf(bot), enemyEyes, math::add(feet, math::v3(0, height, 0))); };
        if (isSeen(EYES) || isSeen(0.8)) continue;
        std::vector<int> steps;
        for (int at = i; at > 0; at = places[at].previous) steps.push_back(places[at].node);
        std::ranges::reverse(steps);
        mSteps.start(bot, std::move(steps));
        mWalks = mCrouches = false;
        mUntil             = 0;
        mHidesTo           = now() + ticks;
        return true;
    }
    return false;
}

bool BotMoves::isHiding() const { return now() < mHidesTo; }

bool BotMoves::goOnHiding(Player& bot, NavGraph const& graph) {
    if (!mSteps.isOnTheWay()) return true;
    mSteps.update(bot, graph, false);
    return false;
}

void BotMoves::stop(Player& bot) {
    mSteps.forget(bot);
    mWalks = mCrouches = false;
    mUntil = mHidesTo = 0;
}

void BotMoves::moveOn(Player& bot) {
    stop(bot);
    mLast = 0;
}

} // namespace xbf::game
