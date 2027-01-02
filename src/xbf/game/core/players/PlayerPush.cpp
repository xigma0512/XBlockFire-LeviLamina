#include "xbf/game/core/players/PlayerPush.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/game/core/c4/HoldToUse.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace xbf::game::PlayerPush {

namespace {
constexpr float MIN_DISTANCE = 0.01f; // closer than this they are at the same spot

Subs gSubs;

struct Body {
    Player* player;
    int     dimension;
    AABB    box;
    Vec3    feet;
    Vec3    push{0, 0, 0};
};

bool overlap(AABB const& a, AABB const& b) {
    return a.min.x < b.max.x && b.min.x < a.max.x && a.min.y < b.max.y && b.min.y < a.max.y && a.min.z < b.max.z
        && b.min.z < a.max.z;
}

// Entity.push() of Java Edition: what `b` gets, `a` gets the opposite. Weaker the closer they are, never upwards.
// Java leaves two at the same spot (one spawn point) as they are; here they get a direction.
Vec3 pushFrom(Vec3 const& a, Vec3 const& b, float strength) {
    float x = b.x - a.x, z = b.z - a.z;
    float distance = std::max(std::abs(x), std::abs(z));
    if (distance < MIN_DISTANCE) {
        x        = MIN_DISTANCE;
        z        = 0;
        distance = MIN_DISTANCE;
    }
    float root  = std::sqrt(distance);
    float scale = std::min(1.0f / root, 1.0f) / root * strength;
    return Vec3{x * scale, 0, z * scale};
}

void pushAll() {
    float const strength = MatchSettings::get().playerPush;
    if (strength <= 0) return;

    std::vector<Body> bodies;
    for (auto* player : allPlayers()) {
        if (!hasLivingBody(*player) || gameModeOf(*player) == GameMode::Spectator) continue;
        if (TeammateView::isActive(*player)) continue;
        bodies.push_back({player, dimensionOf(*player), hitbox(*player), location(*player)});
    }
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies.size(); ++j) {
            auto &a = bodies[i], &b = bodies[j];
            if (a.dimension != b.dimension || !overlap(a.box, b.box) || !MemberManager::sameRoom(*a.player, *b.player)) continue;
            Vec3 const push = pushFrom(a.feet, b.feet, strength);
            a.push          = math::sub(a.push, push);
            b.push          = math::add(b.push, push);
        }
    }
    // One packet for each player, however many stand in them.
    for (auto& body : bodies) {
        if (HoldToUse::isKeptInPlace(idOf(*body.player))) continue; // plants or defuses: only the others give way
        if (body.push.x != 0 || body.push.z != 0) addPlayerVelocity(*body.player, body.push);
    }
}
} // namespace

void init() { gSubs.add(events::tick(), pushAll); }

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::PlayerPush
