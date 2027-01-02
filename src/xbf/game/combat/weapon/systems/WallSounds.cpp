#include "xbf/game/combat/weapon/systems/WallSounds.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/player/RoomAudience.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_map>
#include <vector>

namespace xbf::game::WallSounds {

namespace {
constexpr double RANGE = 16; // blocks; max_distance in sound_definitions.json
// The least time between two bullets on a wall that one player hears: the pellets of a shotgun are one sound, and many guns
// at once do not drown the shots and the steps.
constexpr int   BULLET_INTERVAL_MS = 90;
constexpr float BULLET_VOLUME = 0.6f, KNIFE_VOLUME = 0.7f;

Subs                                       gSubs;
std::unordered_map<PlayerId, std::int64_t> gLastBullet; // ms

std::vector<Player*> listeners(RoomId room, int dimId, Vec3 const& at) {
    auto players = RoomAudience::of(room, dimId);
    std::erase_if(players, [&](Player* player) { return math::distance(headLocation(*player), at) > RANGE; });
    return players;
}

void play(std::vector<Player*> const& players, char const* sound, Vec3 const& at, float volume) {
    if (!players.empty()) playSoundFor(players, sound, at, volume, (float)(0.92 + math::random() * 0.16));
}
} // namespace

void init() {
    gSubs.add(events::playerLeave(), [](Player& player) { gLastBullet.erase(idOf(player)); });
}

void shutdown() {
    gSubs.clear();
    gLastBullet.clear();
}

void bullet(RoomId room, int dimId, Vec3 const& at) {
    auto now     = preciseClock::nowMs();
    auto players = listeners(room, dimId, at);
    std::erase_if(players, [&](Player* player) {
        auto [last, first] = gLastBullet.try_emplace(idOf(*player), now);
        if (!first && now - last->second < BULLET_INTERVAL_MS) return true;
        last->second = now;
        return false;
    });
    play(players, "xblockfire.bullet_wall", at, BULLET_VOLUME);
}

void knife(RoomId room, int dimId, Vec3 const& at) { play(listeners(room, dimId, at), "xblockfire.knife_wall", at, KNIFE_VOLUME); }

} // namespace xbf::game::WallSounds
