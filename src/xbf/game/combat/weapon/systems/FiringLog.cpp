#include "xbf/game/combat/weapon/systems/FiringLog.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Mod.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"
#include "nlohmann/json.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <numbers>
#include <unordered_map>

namespace xbf::game::FiringLog {

namespace {
using Json = nlohmann::ordered_json;

constexpr int    TICKS_PER_SECOND = 20;
constexpr int    SPEED_TICKS      = 5;  // the speed at a shot is the one of this many ticks
constexpr double TELEPORT         = 2;  // blocks in one tick
constexpr double NEAR_CROSSHAIR   = 20; // degrees
// A stretch of walking: this long to get to the full speed, and measured after that.
constexpr int    SETTLE_TICKS  = 10;
constexpr int    MEASURE_TICKS = 40;
constexpr double STRAIGHT      = 0.98; // of the way walked
constexpr double MOVES         = 0.02; // blocks in a tick
constexpr int    STOPS_TICKS   = 3;    // fewer ticks without a step only mean that the packets of the client came late

struct Walk {
    std::string gun;
    bool        held = false, sneaking = false;
    int         ticks = 0; // with all of this unchanged, also those of SETTLE_TICKS
    Vec3        from{};
    double      way = 0;
    int         still = 0; // ticks without a step

    [[nodiscard]] bool same(Walk const& other) const {
        return gun == other.gun && held == other.held && sneaking == other.sneaking;
    }
};

struct State {
    std::optional<Vec3>                        place;
    std::deque<double>                         steps; // blocks in each of the last ticks, level
    Walk                                       walk;
    std::map<std::pair<std::string, bool>, double> freeSpeed; // gun, sneaking -> without the trigger
    std::string                                number; // "p1"
};

Subs                                gSubs;
std::unordered_map<PlayerId, State> gStates;
std::ofstream                       gFile;
bool                                gTried  = false; // to open it, once
int                                 gNumber = 0;

double rounded(double value) { return std::round(value * 100) / 100; }
double level(Vec3 const& way) { return std::hypot(way.x, way.z); }

std::string timeNow(char const* format, bool withMs) {
    using namespace std::chrono;
    auto        now  = system_clock::now();
    std::time_t time = system_clock::to_time_t(now);
    std::tm     local{};
    localtime_s(&local, &time);
    char        text[64];
    std::string result{text, std::strftime(text, sizeof text, format, &local)};
    if (!withMs) return result;
    auto ms = std::to_string(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
    return result + "." + std::string(3 - ms.size(), '0') + ms;
}

void open() {
    auto            folder = dataDir() / "firing";
    auto            name   = timeNow("%Y%m%d-%H%M%S", false);
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    gFile.open(folder / (name + ".jsonl"), std::ios::binary | std::ios::app);
    if (gFile) xbf::logger().info("Firing log: {}.jsonl", name);
    else xbf::logger().warn("Firing log: {}.jsonl cannot be written", name);
}

Json line(char const* type, PlayerId id) {
    auto& number = gStates[id].number;
    if (number.empty()) number = "p" + std::to_string(++gNumber);
    return {{"type", type}, {"time", timeNow("%Y-%m-%dT%H:%M:%S", true)}, {"player", number}};
}

void write(Json const& json) {
    if (!std::exchange(gTried, true)) open();
    if (gFile) gFile << json.dump() << std::endl;
}

double speedOf(PlayerId id) {
    auto it = gStates.find(id);
    if (it == gStates.end() || it->second.steps.empty()) return 0;
    double way = 0;
    for (double step : it->second.steps) way += step;
    return way / (double)it->second.steps.size() * TICKS_PER_SECOND;
}

void writeWalk(PlayerId id, State& state, double speed) {
    auto& walk = state.walk;
    auto& free = state.freeSpeed[{walk.gun, walk.sneaking}];
    if (!walk.held) free = speed;
    auto json        = line("walk", id);
    json["gun"]      = walk.gun;
    json["held"]     = walk.held;
    json["sneaking"] = walk.sneaking;
    json["speed"]    = rounded(speed);
    json["share"]    = walk.held && free > 0 ? Json(rounded(speed / free)) : Json();
    write(json);
}

void updateWalk(Player& player, State& state, Vec3 const& now, double step) {
    auto const* hand = hasLivingBody(player) ? &mainhandItem(player) : nullptr;
    auto        gun  = hand ? ActorManager::getActor(*hand) : nullptr;
    Walk        current{.gun = gun ? gun->config.id : "", .held = isUsingItem(player), .sneaking = isSneaking(player)};
    auto&       walk = state.walk;

    walk.still = step < MOVES ? walk.still + 1 : 0;
    if (!gun || !isOnGround(player) || walk.still >= STOPS_TICKS || !walk.same(current)) {
        walk = current;
        return;
    }
    if (++walk.ticks <= SETTLE_TICKS) {
        walk.from = now;
        return;
    }
    walk.way += step;
    if (walk.ticks < SETTLE_TICKS + MEASURE_TICKS) return;
    double straight = level(math::sub(now, walk.from));
    if (straight >= walk.way * STRAIGHT) writeWalk(idOf(player), state, straight / MEASURE_TICKS * TICKS_PER_SECOND);
    walk.ticks = SETTLE_TICKS;
    walk.from  = now;
    walk.way   = 0;
}

void onTick() {
    for (auto* player : allPlayers()) {
        auto& state  = gStates[idOf(*player)];
        Vec3  now    = location(*player);
        Vec3  before = std::exchange(state.place, now).value_or(now);
        double step  = level(math::sub(now, before));
        if (step > TELEPORT) {
            state.steps.clear();
            state.walk = {};
            continue;
        }
        state.steps.push_back(step);
        if (state.steps.size() > SPEED_TICKS) state.steps.pop_front();
        if (!isSimulated(*player)) updateWalk(*player, state, now, step);
    }
}

// The enemy the shooter most likely aimed at, when the shot has missed.
Player* nearCrosshair(Player& shooter, Vec3 const& eye, Vec3 const& view) {
    Player* found = nullptr;
    double  best  = std::cos(NEAR_CROSSHAIR * std::numbers::pi / 180);
    for (auto* player : allPlayers()) {
        if (player == &shooter || dimensionOf(*player) != dimensionOf(shooter) || !MemberManager::isFighting(*player)) continue;
        if (MemberManager::getPlayerTeam(*player) == MemberManager::getPlayerTeam(shooter)) continue;
        Vec3   head  = headLocation(*player);
        double angle = math::dot(view, math::normalize(math::sub(math::lerp(location(*player), head, 0.6), eye)));
        if (angle < best || isLineBlocked(dimensionOf(shooter), eye, head)) continue;
        best  = angle;
        found = player;
    }
    return found;
}

char const* toString(ShotSpread::Reason reason) {
    switch (reason) {
    case ShotSpread::Reason::InAir: return "air";
    case ShotSpread::Reason::Scope: return "scope";
    default: return "spray";
    }
}
} // namespace

void init() {
    gSubs.add(events::tick(), onTick);
    gSubs.add(events::playerLeave(), [](Player& player) { gStates.erase(idOf(player)); });
}

void shutdown() {
    gSubs.clear();
    gStates.clear();
    gFile.close();
    gTried  = false;
    gNumber = 0;
}

void shot(Player& shooter, Fired const& fired, Vec3 const& view, std::optional<BulletSystem::BulletHit> const& hit) {
    if (isSimulated(shooter)) return;
    auto target = hit;
    if (!target) {
        if (auto* enemy = nearCrosshair(shooter, fired.eye, view)) target = BulletSystem::BulletHit{idOf(*enemy), math::distance(fired.feet, location(*enemy))};
    }
    auto json            = line("shot", idOf(shooter));
    json["gun"]          = fired.gun;
    json["shot"]         = fired.shotOfSpray;
    json["spread"]       = !fired.ruled ? Json() : Json(fired.spread.wide() ? "wide" : "accurate");
    json["reason"]       = fired.spread.wide() ? Json(toString(fired.spread.reason)) : Json();
    json["random"]       = fired.spread.radians;
    json["mode"]         = fired.climb ? Recoil::toString(Recoil::mode()) : "step";
    json["climb"]        = fired.climb ? Json(rounded(*fired.climb)) : Json();
    json["pitch"]        = rounded(-std::asin(std::clamp((double)view.y, -1.0, 1.0)) * 180 / std::numbers::pi);
    json["sent"]         = fired.sentPitch ? Json(rounded(*fired.sentPitch)) : Json();
    json["held"]         = fired.held;
    json["hit"]          = hit.has_value();
    json["distance"]     = target ? Json(rounded(target->distance)) : Json();
    json["shooterSpeed"] = rounded(speedOf(idOf(shooter)));
    json["targetSpeed"]  = target ? Json(rounded(speedOf(target->target))) : Json();
    write(json);
}

void view(Player& player, double pitch, ViewKick::Ledger::Report const& report, double left) {
    auto json       = line("view", idOf(player));
    json["pitch"]   = rounded(pitch);
    json["moved"]   = rounded(report.moved);
    json["arrived"] = report.arrived;
    json["lost"]    = report.lost;
    json["left"]    = rounded(left);
    write(json);
}

void viewReturns(Player& player, double sentPitch) {
    auto json    = line("return", idOf(player));
    json["sent"] = rounded(sentPitch);
    write(json);
}

} // namespace xbf::game::FiringLog
