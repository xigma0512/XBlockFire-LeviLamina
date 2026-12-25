#include "xbf/game/combat/weapon/systems/bullet/LagCompensation.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/util/Lifetime.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <unordered_map>

namespace xbf::game::LagCompensation {

namespace {
constexpr int HISTORY_MS = 600; // how far back boxAt() knows the hitboxes

struct Sample {
    double time; // ms
    AABB   box;
};

Subs                                             gSubs;
std::unordered_map<PlayerId, std::deque<Sample>> gHistory; // oldest first, one sample per tick

// Between two ticks nobody walks this far or falls this deep: a teleport (new round, respawn).
bool isJump(AABB const& a, AABB const& b) {
    return std::hypot(a.min.x - b.min.x, a.min.z - b.min.z) > 2 || std::abs(a.min.y - b.min.y) > 5;
}

void record() {
    double now = preciseClock::steadyMs();
    for (auto* player : allPlayers()) {
        auto&       samples = gHistory[idOf(*player)];
        AABB        box     = hitbox(*player);
        if (!samples.empty() && isJump(samples.back().box, box)) samples.clear();
        samples.push_back({now, box});
        while (samples.front().time < now - HISTORY_MS) samples.pop_front();
    }
}

AABB between(Sample const& a, Sample const& b, double time) {
    double t = b.time > a.time ? std::clamp((time - a.time) / (b.time - a.time), 0.0, 1.0) : 1.0;
    AABB   box;
    box.min = math::lerp(a.box.min, b.box.min, t);
    box.max = math::lerp(a.box.max, b.box.max, t);
    return box;
}
} // namespace

void init() {
    gSubs.add(events::tick(), record);
    gSubs.add(events::playerLeave(), [](Player& player) { gHistory.erase(idOf(player)); });
}

void shutdown() {
    gSubs.clear();
    gHistory.clear();
}

double rewindMs(Player const& shooter) {
    auto const& settings = WeaponSettings::get().lagCompensation;
    if (!settings.enabled || isSimulated(shooter)) return 0; // a bot sees everybody where they are
    return std::min(pingOf(shooter).value_or(0) + settings.interpolationMs, settings.maxRewindMs);
}

AABB boxAt(Player const& player, double msAgo) {
    Sample later{preciseClock::steadyMs(), hitbox(player)};
    double time = later.time - msAgo;
    auto   it   = gHistory.find(idOf(player));
    if (msAgo <= 0 || it == gHistory.end() || it->second.empty() || isJump(it->second.back().box, later.box)) return later.box;
    for (auto sample = it->second.rbegin(); sample != it->second.rend(); ++sample) {
        if (sample->time <= time) return between(*sample, later, time);
        later = *sample;
    }
    return later.box; // the history starts later than that
}

} // namespace xbf::game::LagCompensation
