#include "xbf/game/combat/weapon/systems/bullet/LagCalibration.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/bullet/LagCompensation.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/BotManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/io/Logger.h"
#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <vector>

namespace xbf::game::LagCalibration {

namespace {
// Within reach of a hand. The lane is at 45 degrees to the world axes: every side of the bot's box moves along its normal.
constexpr double LANE_DISTANCE = 1.9;  // blocks from the tester to the middle of the lane
constexpr double LANE_HALF     = 0.8;  // the bot turns this far from the middle
constexpr float  WALK_SPEED    = 0.04f; // movement attribute; slow: longer between two turns
constexpr int    MAX_DELAY_MS  = 400;  // searched delays; the bot must not have turned for as long
constexpr int    STEP_MS       = 2;
constexpr double MAX_ERROR     = 0.02; // blocks between the point that was hit and the bot's surface at the best delay
constexpr size_t ENOUGH        = 15;   // hits in each direction that end the measurement
constexpr size_t LEAST         = 5;    // hits in each direction needed for a result

struct Run {
    PlayerId            tester;
    std::string         bot;
    Vec3                middle;
    Vec3                side; // unit vector along the lane
    int                 heading  = 1;
    std::uint64_t       turnedAt = 0;
    std::vector<double> delays[2]; // ms, without the ping; [0]: walking forth, [1]: back
};

Subs               gSubs;
std::optional<Run> gRun;

double median(std::vector<double> values) {
    auto middle = values.begin() + (std::ptrdiff_t)values.size() / 2;
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}

size_t hits(Run const& run) { return std::min(run.delays[0].size(), run.delays[1].size()); }

// The client may pick a box slightly larger than the real one: too early in one direction is as much too late in the other.
int result(Run const& run) { return (int)std::lround((median(run.delays[0]) + median(run.delays[1])) / 2); }

void walk(SimulatedPlayer& bot) {
    gRun->turnedAt = scheduler().currentTick();
    bot.simulateWorldMove(math::scale(gRun->side, gRun->heading));
}

// Ends the run and tells its result. The setting stays: it is the same for everyone.
std::string finish() {
    Run run = std::move(*gRun);
    gRun.reset();
    BotManager::remove(run.bot);
    if (hits(run) < LEAST) return L::translate("lagtest.too_few", LEAST);
    return L::translate("lagtest.result", result(run), WeaponSettings::get().lagCompensation.interpolationMs);
}

void update() {
    if (!gRun) return;
    auto* tester = findPlayer(gRun->tester);
    auto* bot    = findPlayerByName(gRun->bot);
    double at     = bot ? math::dot(math::sub(location(*bot), gRun->middle), gRun->side) : 0;
    bool   onLane = bot && bot->isSimulatedPlayer() && bot->isAlive() && std::abs(at) < 2 * LANE_HALF;
    if (!tester || !onLane || !PhaseManager::inLobby()) {
        std::string text = finish();
        if (tester) sendMessage(*tester, cat(FC::Gray, ">> ", FC::Yellow, text));
        return;
    }
    setMovementSpeed(*bot, WALK_SPEED); // set again by GunWeight whenever the bot's hand changes
    if (at * gRun->heading < LANE_HALF) return;
    gRun->heading = -gRun->heading;
    walk(static_cast<SimulatedPlayer&>(*bot));
}

// How far the point the client hit is from where it would be, had the client shown the bot as it was `ms` ago.
double error(Player const& bot, Player const& tester, Vec3 const& hit, double ms) {
    AABB box = LagCompensation::boxAt(bot, ms);
    Vec3 eye = math::add(headLocation(tester), math::v3(0, 0.1, 0));
    if (double distance = math::distance(eye, hit); distance < 6) {
        auto entry = rayBox(eye, math::normalize(math::sub(hit, eye)), box, distance + 1);
        return entry ? std::abs(*entry - distance) : 1e9;
    }
    // Relative to the bot (sources disagree about what clients send): the point has to be in the line of sight.
    Vec3 view = viewDirection(tester);
    Vec3 to   = math::v3((box.min.x + box.max.x) / 2 + hit.x - eye.x, 0, (box.min.z + box.max.z) / 2 + hit.z - eye.z);
    return std::abs(view.x * to.z - view.z * to.x) / std::hypot(view.x, view.z);
}

// Returns true for hits on the bot of the measurement: they do nothing else.
bool onHit(Player& player, Actor& target, Vec3 const& hit) {
    if (!gRun || gRun->tester != idOf(player) || !target.isPlayer()) return false;
    auto& bot = static_cast<Player&>(target);
    if (nameOf(bot) != gRun->bot) return false;
    auto reply = [&](std::string const& text) { sendMessage(player, cat(FC::Gray, ">> ", FC::White, text)); };

    if (scheduler().currentTick() < gRun->turnedAt + MAX_DELAY_MS / 50 + 1) {
        reply(L::translate("lagtest.turned"));
        return true;
    }
    double best = 1e9;
    int    delay = 0, ping = pingOf(player).value_or(0);
    for (int ms = 0; ms <= MAX_DELAY_MS; ms += STEP_MS) {
        double e = error(bot, player, hit, ms);
        if (e >= best) continue;
        best  = e;
        delay = ms;
    }
    logger().info("lagtest: hit ({:.3f} {:.3f} {:.3f}) heading {} delay {} error {:.3f} ping {}", hit.x, hit.y, hit.z, gRun->heading, delay, best, ping);
    if (best > MAX_ERROR) {
        reply(L::translate("lagtest.missed"));
        return true;
    }
    gRun->delays[gRun->heading > 0 ? 0 : 1].push_back(delay - ping);
    reply(L::translate("lagtest.hit", gRun->delays[0].size(), gRun->delays[1].size(), ENOUGH));
    if (hits(*gRun) >= ENOUGH) reply(finish());
    return true;
}
} // namespace

void init() {
    gSubs.add(events::tick(), update);
    events::setActorHitHandler(onHit);
}

void shutdown() {
    events::setActorHitHandler({});
    gSubs.clear();
    gRun.reset(); // the bot leaves with all others
}

Result toggle(Player& tester) {
    if (gRun) return {finish(), true};
    if (!PhaseManager::inLobby()) return {L::translate("lagtest.not_in_match"), false};

    Vec3 view    = viewDirection(tester);
    Vec3 forward = std::abs(view.x) > std::abs(view.z) ? math::v3(std::copysign(1, view.x), 0, 0) : math::v3(0, 0, std::copysign(1, view.z));
    Run  run{.tester = idOf(tester), .middle = math::add(location(tester), math::scale(forward, LANE_DISTANCE))};
    run.side = math::rotateY(forward, std::numbers::pi / 4);

    int  dim   = dimensionOf(tester);
    Vec3 up    = math::v3(0, 1, 0);
    Vec3 start = math::add(math::add(run.middle, up), math::scale(run.side, -LANE_HALF - 0.5));
    Vec3 end   = math::add(math::add(run.middle, up), math::scale(run.side, LANE_HALF + 0.5));
    if (isLineBlocked(dim, start, end) || isLineBlocked(dim, headLocation(tester), end)) return {L::translate("lagtest.no_room"), false};

    auto  name = BotManager::add(TeamEnum::Defender, run.middle);
    auto* bot  = name ? findPlayerByName(*name) : nullptr;
    if (!bot) return {L::translate("bot.add_failed"), false};
    run.bot = *name;
    gRun    = std::move(run);
    walk(static_cast<SimulatedPlayer&>(*bot));
    return {L::translate("lagtest.started", ENOUGH), true};
}

} // namespace xbf::game::LagCalibration
