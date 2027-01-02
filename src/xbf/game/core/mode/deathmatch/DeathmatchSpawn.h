#pragma once

#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/settings/GameMaps.h"

namespace xbf::game {

namespace DeathmatchSpawn {
// team must be Attacker or Defender. Uses map.positions.dm_spawns[team], falling back to spawns[team].
Position randomSpawn(GameMapType const& map, TeamEnum team);
} // namespace DeathmatchSpawn

} // namespace xbf::game
