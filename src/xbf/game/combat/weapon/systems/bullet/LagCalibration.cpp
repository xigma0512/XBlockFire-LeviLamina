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

#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace xbf::game::LagCalibration {

namespace {
constexpr double LANE_DISTANCE = 8;    // blocks in front of the tester
constexpr double LANE_HALF     = 3;    // the bot turns this far from the middle
constexpr int    MAX_DELAY_MS  = 500;  // searched delays; the bot must not have turned for as long
constexpr int    STEP_MS       = 5;
constexpr double MAX_MISS      = 0.05; // blocks between the line of fire and the middle of the bot at the best delay
constexpr size_t ENOUGH        = 20;   // shots that end the measurement
constexpr size_t LEAST         = 8;    // shots needed to keep the result

struct Run {
    PlayerId            tester;
    std::string         bot;
    Vec3                middle;
    Vec3                side; // unit vector along the lane
    int                 heading  = 1;
    std::uint64_t       turnedAt = 0;
    std::vector<double> delays; // ms, without the ping
};

Subs               gSubs;
std::optional<Run> gRun;

double median(std::vector<double> values) {
    std::ranges::sort(values);
    size_t half = values.size() / 2;
    return values.size() % 2 ? values[half] : (values[half - 1] + values[half]) / 2;
}

void walk(SimulatedPlayer& bot) {
    gRun->turnedAt = scheduler().currentTick();
    bot.simulateWorldMove(math::scale(gRun->side, gRun->heading), 1.0f);
}

// Ends the run. The median becomes the setting if there are enough shots.
std::string finish() {
    Run run = std::move(*gRun);
    gRun.reset();
    BotManager::remove(run.bot);
    if (run.delays.size() < LEAST) return L::translate("lagtest.too_few", run.delays.size(), LEAST);
    int before = WeaponSettings::get().lagCompensation.interpolationMs;
    WeaponSettings::saveInterpolation((int)std::lround(median(run.delays)));
    return L::translate("lagtest.saved", run.delays.size(), before, WeaponSettings::get().lagCompensation.interpolationMs);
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
    if (at * gRun->heading < LANE_HALF) return;
    gRun->heading = -gRun->heading;
    walk(static_cast<SimulatedPlayer&>(*bot));
}
} // namespace

void init() { gSubs.add(events::tick(), update); }

void shutdown() {
    gSubs.clear();
    gRun.reset(); // the bot leaves with all others
}

Result toggle(Player& tester) {
    if (gRun) return {finish(), true};
    if (!PhaseManager::inLobby()) return {L::translate("lagtest.not_in_match"), false};

    Vec3 view    = viewDirection(tester);
    Vec3 forward = math::normalize(math::v3(view.x, 0, view.z));
    Run  run{.tester = idOf(tester), .middle = math::add(location(tester), math::scale(forward, LANE_DISTANCE))};
    run.side = math::v3(-forward.z, 0, forward.x);

    // Room to walk, and a free view of all of it
    int  dim = dimensionOf(tester);
    Vec3 eye = headLocation(tester), up = math::v3(0, 1, 0);
    Vec3 left  = math::add(math::add(run.middle, up), math::scale(run.side, -LANE_HALF - 1));
    Vec3 right = math::add(math::add(run.middle, up), math::scale(run.side, LANE_HALF + 1));
    if (isLineBlocked(dim, left, right) || isLineBlocked(dim, eye, left) || isLineBlocked(dim, eye, right))
        return {L::translate("lagtest.no_room"), false};

    auto  name = BotManager::add(TeamEnum::Defender, run.middle);
    auto* bot  = name ? findPlayerByName(*name) : nullptr;
    if (!bot) return {L::translate("bot.add_failed"), false};
    run.bot = *name;
    gRun    = std::move(run);
    walk(static_cast<SimulatedPlayer&>(*bot));
    return {L::translate("lagtest.started", ENOUGH), true};
}

void onShot(Player& shooter) {
    if (!gRun || gRun->tester != idOf(shooter)) return;
    auto* bot = findPlayerByName(gRun->bot);
    if (!bot) return;
    auto reply = [&](std::string const& text) { sendMessage(shooter, cat(FC::Gray, ">> ", FC::White, text)); };

    if (scheduler().currentTick() < gRun->turnedAt + MAX_DELAY_MS / 50 + 2) return reply(L::translate("lagtest.turned"));

    Vec3   eye = headLocation(shooter), view = viewDirection(shooter);
    double length = std::hypot(view.x, view.z), best = 1e9;
    int    delay = 0;
    if (length < 1e-3) return;
    for (int ms = 0; ms <= MAX_DELAY_MS; ms += STEP_MS) {
        AABB   box  = LagCompensation::boxAt(*bot, ms);
        double x    = (box.min.x + box.max.x) / 2 - eye.x, z = (box.min.z + box.max.z) / 2 - eye.z;
        double miss = std::abs(view.x * z - view.z * x) / length; // seen from above
        if (miss < best) {
            best  = miss;
            delay = ms;
        }
    }
    if (best > MAX_MISS) return reply(L::translate("lagtest.missed"));

    int ping = pingOf(shooter).value_or(0);
    gRun->delays.push_back(delay - ping);
    reply(L::translate("lagtest.shot", gRun->delays.size(), delay, ping, std::lround(median(gRun->delays))));
    if (gRun->delays.size() >= ENOUGH) reply(finish());
}

} // namespace xbf::game::LagCalibration
