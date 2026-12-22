#include "xbf/game/combat/weapon/systems/bullet/AimSync.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <numbers>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace xbf::game::AimSync {

namespace {
// The trigger is handled about 5 ms after the input it belongs to (one round of the server's main loop). An older input is
// not that one: wait for the next.
constexpr double TOGETHER_MS = 15;
// Without an input for this long the shot takes the newest direction there is.
constexpr double MAX_WAIT_MS = 100;
// Inputs further apart than this say nothing about the time between them.
constexpr double MAX_GAP_MS = 150;

struct Input {
    double time = 0; // ms
    Vec2   rot{};    // pitch, yaw
};

struct Pending {
    double time;
    bool   trigger;
    Shot   shot; // empty: already fired, only traced
    // trace
    Vec2   server{};
    Input  latest{};
};

struct State {
    std::optional<Input> previous, latest;
    std::vector<Pending> pending;
};

Subs                                gSubs;
Mode                                gMode = Mode::Wait;
std::unordered_map<PlayerId, State> gStates;
std::unordered_set<PlayerId>        gTraced;

double nowMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Vec3 directionOf(Vec2 const& rot) {
    double pitch = rot.x * std::numbers::pi / 180, yaw = rot.y * std::numbers::pi / 180;
    return math::v3(-std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch));
}

double degreesBetween(Vec2 const& a, Vec2 const& b) {
    return std::acos(std::clamp(math::dot(directionOf(a), directionOf(b)), -1.0, 1.0)) * 180 / std::numbers::pi;
}

Vec2 between(Input const& a, Input const& b, double time) {
    if (b.time <= a.time || b.time - a.time > MAX_GAP_MS) return b.rot;
    double t   = std::clamp((time - a.time) / (b.time - a.time), 0.0, 1.0);
    double yaw = std::remainder((double)b.rot.y - a.rot.y, 360.0); // the short way round
    return Vec2{(float)(a.rot.x + (b.rot.x - a.rot.x) * t), (float)(a.rot.y + yaw * t)};
}

void trace(Player& player, Pending const& shot, Input const& next, Vec2 const& used) {
    auto line = std::format(
        "aimtest: {} mode {} since input {:.1f} next after {:.1f} server ({:.2f} {:.2f}) latest ({:.2f} {:.2f}) next ({:.2f} {:.2f}) used ({:.2f} {:.2f})",
        shot.trigger ? "trigger" : "clock", (int)gMode, shot.time - shot.latest.time, next.time - shot.time, shot.server.x, shot.server.y,
        shot.latest.rot.x, shot.latest.rot.y, next.rot.x, next.rot.y, used.x, used.y
    );
    logger().info("{}", line);
    if (!shot.trigger) return;
    sendMessage(
        player,
        cat(FC::Gray, ">> ", FC::White,
            std::format("原本的方向差 {:.1f}°，這一槍差 {:.1f}°，等了 {:.0f} ms", degreesBetween(shot.server, next.rot),
                        degreesBetween(used, next.rot), shot.shot ? next.time - shot.time : 0.0))
    );
}

// Fires everything that waited. `next` is the newest input.
void release(Player& player, State& state, Input const& next) {
    auto id      = idOf(player);
    auto before  = state.previous.value_or(next);
    auto pending = std::exchange(state.pending, {}); // a shot may end the match: nothing of `state` is used after this
    double now   = nowMs();
    for (auto& shot : pending) {
        Vec2 used = next.rot;
        if (!shot.shot) used = gMode == Mode::Server ? shot.server : shot.latest.rot;
        else if (!shot.trigger) used = between(before, next, shot.time);
        if (gTraced.contains(id)) trace(player, shot, next, used);
        if (shot.shot) shot.shot(player, directionOf(used), now - shot.time);
    }
}

void onInput(Player& player, Vec2 const& rot) {
    auto& state    = gStates[idOf(player)];
    state.previous = state.latest;
    state.latest   = Input{nowMs(), rot};
    if (!state.pending.empty()) release(player, state, Input(*state.latest));
}

void onTick() {
    double                now = nowMs();
    std::vector<PlayerId> late;
    for (auto& [id, state] : gStates)
        if (!state.pending.empty() && now - state.pending.front().time > MAX_WAIT_MS) late.push_back(id);
    for (auto id : late) {
        auto it = gStates.find(id);
        if (it == gStates.end()) continue;
        if (auto* player = findPlayer(id)) release(*player, it->second, Input(*it->second.latest));
    }
}
} // namespace

void init() {
    gSubs.add(events::authInput(), onInput);
    gSubs.add(events::tick(), onTick);
    gSubs.add(events::playerLeave(), [](Player& player) {
        gStates.erase(idOf(player));
        gTraced.erase(idOf(player));
    });
}

void shutdown() {
    gSubs.clear();
    gStates.clear();
    gTraced.clear();
}

void setMode(Mode mode) { gMode = mode; }
Mode mode() { return gMode; }

void aim(Player& shooter, bool trigger, Shot shot) {
    auto   it  = gStates.find(idOf(shooter));
    double now = nowMs();
    // Bots send no input.
    if (it == gStates.end() || !it->second.latest || now - it->second.latest->time > MAX_GAP_MS) {
        shot(shooter, viewDirection(shooter), 0);
        return;
    }
    auto&   state = it->second;
    Pending pending{now, trigger, {}, rotation(shooter), *state.latest};
    bool    together = trigger && now - state.latest->time <= TOGETHER_MS;
    if (gMode == Mode::Wait && !together) {
        pending.shot = std::move(shot);
        state.pending.push_back(std::move(pending));
        return;
    }
    if (gTraced.contains(idOf(shooter))) state.pending.push_back(pending);
    shot(shooter, gMode == Mode::Server ? viewDirection(shooter) : directionOf(pending.latest.rot), 0);
}

bool toggleTrace(Player const& player) {
    if (gTraced.erase(idOf(player))) return false;
    gTraced.insert(idOf(player));
    return true;
}

} // namespace xbf::game::AimSync
