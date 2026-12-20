#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"

#include "xbf/api/Math.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/world/MapRegister.h"

#include <cmath>

namespace xbf::game::DeathmatchSpawn {

Position randomSpawn(TeamEnum team) {
    auto const& map = MapRegister::getMap(gameroom().gameMapId());

    auto const& dm = team == TeamEnum::Attacker ? map.positions.dm_spawns.Attacker : map.positions.dm_spawns.Defender;
    auto const& normal =
        team == TeamEnum::Attacker ? map.positions.spawns.Attacker : map.positions.spawns.Defender;

    // `dm_spawns?.[team] ?? spawns[team]`: an unconfigured (empty) dm list falls back to the regular spawns.
    auto const& spawns = dm.empty() ? normal : dm;
    if (spawns.empty()) return Position{0, 0, 0}; // PORT-FIX: the original would return undefined here.
    auto index = (size_t)std::floor(xbf::math::random() * (double)spawns.size());
    return spawns[std::min(index, spawns.size() - 1)];
}

} // namespace xbf::game::DeathmatchSpawn
