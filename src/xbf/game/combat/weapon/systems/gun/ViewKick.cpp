#include "xbf/game/combat/weapon/systems/gun/ViewKick.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Server.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/weapon/systems/FiringLog.h"
#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lifetime.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace xbf::game::ViewKick {

namespace {
// The same times as the climb of the bullets (ClimbingRecoil).
constexpr double REST_MS   = 200;
constexpr double RETURN_MS = 300;
constexpr double STEP      = 0.75; // degrees given back by one packet, so that the way back is no jump
constexpr int    MOST_STEPS = 6;   // one per tick
constexpr double SMALLEST  = 0.1;  // less is not worth a packet: each one undoes what the mouse does meanwhile
constexpr double NOTICEABLE = 0.5; // the player moves the view on purpose
constexpr double FLICK     = 20;   // or was turned by the server, e.g. for a new round
constexpr double SOONEST   = 0.7;  // of the ping, which is an average: earlier no answer can be here
constexpr double LOST_MS   = 100;  // on top of the ping
constexpr double BUSY_MS   = 1000;
constexpr double DEFAULT_PING = 100;

struct State {
    Ledger ledger;
    float  yaw = 0; // of the newest input
};
Subs                                gSubs;
std::unordered_map<PlayerId, State> gStates;

bool mayTurn(Player& player) {
    if (isSimulated(player) || !hasLivingBody(player)) return false;
    return combatRules().inLobby() || MemberManager::isFighting(player);
}

// Returns the pitch, as the client counts it: down is positive.
double turn(Player& player, double up) {
    PlayerId id   = idOf(player);
    auto     send = [id, up] {
        auto* p  = findPlayer(id);
        auto  it = gStates.find(id);
        if (p && it != gStates.end() && mayTurn(*p)) turnView(*p, Vec2{(float)-up, it->second.yaw});
    };
    int delay = Recoil::viewDelayMs();
    if (delay > 0) preciseClock::scheduler().runTimeout(send, preciseClock::steps(delay));
    else send();
    return -up;
}

double sendTime(double now) { return now + Recoil::viewDelayMs(); }

void onInput(Player& player, Vec2 const& rot) {
    if (isSimulated(player)) return;
    double now    = preciseClock::steadyMs();
    auto&  state  = gStates[idOf(player)];
    bool   busy   = state.ledger.busy(now);
    state.yaw     = rot.y;
    auto   report = state.ledger.input(now, -rot.x, pingOf(player).value_or((int)DEFAULT_PING));
    if (busy) FiringLog::view(player, rot.x, report, state.ledger.left());
}

void onTick() {
    double now = preciseClock::steadyMs();
    for (auto& [id, state] : gStates) {
        if (state.ledger.left() <= 0) continue;
        auto* player = findPlayer(id);
        if (!player || !mayTurn(*player)) {
            state.ledger = {}; // the next life begins with another view
            continue;
        }
        if (auto up = state.ledger.comeBack(now, sendTime(now))) FiringLog::viewReturns(*player, turn(*player, *up));
    }
}
} // namespace

Ledger::Report Ledger::input(double now, double up, double ping) {
    Report report;
    double before = std::exchange(mUp, up).value_or(up);

    // How far this is from a view at `from` with the mouse going on as before, for a part of the tick at least.
    auto missed = [&](double from) {
        double to = from + mPace;
        return std::max({0.0, std::min(from, to) - up, up - std::max(from, to)});
    };
    // The last packet that has arrived: the ones before it do not show any more.
    int    last     = -1;
    double distance = missed(before);
    for (int i = 0; i < (int)mUnseen.size() && mUnseen[i].sentAt + ping * SOONEST <= now; ++i) {
        double other = missed(mUnseen[i].up);
        if (other >= distance) continue;
        last     = i;
        distance = other;
    }
    report.moved = up - before;
    bool kicked  = false; // by the last of the kicks
    if (last >= 0) {
        kicked         = std::any_of(mUnseen.begin(), mUnseen.begin() + last + 1, [](Packet const& packet) { return packet.change > 0; });
        report.moved   = up - mUnseen[last].up;
        report.arrived = last + 1;
        // A step down that has turned the view up: the player was faster.
        if (!kicked) mLeft += std::max(0.0, mUnseen[last].up - before);
        mUnseen.erase(mUnseen.begin(), mUnseen.begin() + last + 1);
    }
    for (; !mUnseen.empty() && now - mUnseen.front().sentAt > ping + LOST_MS; mUnseen.pop_front()) {
        ++report.lost;
        if (double kick = mUnseen.front().change; kick > 0) {
            mAim  -= kick;
            mKicks = std::max(0.0, mKicks - kick);
        }
    }

    double down = std::min(0.0, report.moved);
    mPace       = report.moved;
    mDrift     += report.moved;
    mAim       += report.moved;
    mKicks      = std::max(0.0, mKicks + down);
    mLeft       = std::max(0.0, mLeft + down);
    if (kicked && !kicksUnseen()) mLeft = std::max(0.0, up - (mAim - mKicks));
    if (std::abs(report.moved) > FLICK || (mSteps > 0 && std::abs(mDrift) > NOTICEABLE)) {
        mAim   = expected();
        mKicks = mLeft = 0;
        mSteps = 0;
    }
    return report;
}

bool Ledger::kicksUnseen() const {
    return std::ranges::any_of(mUnseen, [](Packet const& packet) { return packet.change > 0; });
}

double Ledger::expected() const {
    double up = *mUp;
    for (auto const& packet : mUnseen) up += packet.change;
    return up;
}

std::optional<double> Ledger::send(double from, double change, double sentAt) {
    double up = std::clamp(from + change, -90.0, 90.0);
    if (std::abs(up - from) < 0.01) return std::nullopt;
    mUnseen.push_back({sentAt, up, up - from});
    return up;
}

std::optional<double> Ledger::shot(double now, double rise, double sentAt) {
    if (!mUp) return std::nullopt;
    if (now >= mLastShot + REST_MS && !kicksUnseen()) { // a new spray, maybe on the way back from the last one
        mAim   = expected();
        mKicks = mLeft;
    }
    mLastShot = now;
    mSteps    = 0;
    auto up   = send(mAim, rise, sentAt);
    if (up) {
        mKicks += *up - mAim;
        mAim    = *up;
    }
    return up;
}

std::optional<double> Ledger::comeBack(double now, double sentAt) {
    if (now < mLastShot + REST_MS) return std::nullopt;
    if (mSteps == 0) {
        if (kicksUnseen() || mLeft < SMALLEST) return std::nullopt;
        mSteps    = std::clamp((int)std::ceil(mLeft / STEP), 1, MOST_STEPS);
        mStepMs   = RETURN_MS / mSteps;
        mNextStep = now;
        mDrift    = 0;
    }
    if (now < mNextStep) return std::nullopt;
    double give = mLeft / mSteps--;
    mNextStep += mStepMs;
    mLeft     -= give;
    return send(expected(), -give, sentAt);
}

bool Ledger::busy(double now) const { return mLeft > 0 || !mUnseen.empty() || now < mLastShot + BUSY_MS; }

void init() {
    gSubs.add(events::authInput(), onInput);
    gSubs.add(events::tick(), onTick);
    gSubs.add(events::playerLeave(), [](Player& player) { gStates.erase(idOf(player)); });
}

void shutdown() {
    gSubs.clear();
    gStates.clear();
}

std::optional<double> shot(Player& shooter, double rise) {
    auto it = gStates.find(idOf(shooter));
    if (it == gStates.end() || !mayTurn(shooter)) return std::nullopt;
    double now = preciseClock::steadyMs();
    auto   up  = it->second.ledger.shot(now, rise, sendTime(now));
    return up ? std::optional(turn(shooter, *up)) : std::nullopt;
}

} // namespace xbf::game::ViewKick
