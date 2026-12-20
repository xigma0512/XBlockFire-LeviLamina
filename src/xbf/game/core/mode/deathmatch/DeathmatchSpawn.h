#pragma once

#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/settings/GameMaps.h"

namespace xbf::game {

// modules/core/gamemodes/Deathmatch/DeathmatchSpawn.ts
namespace DeathmatchSpawn {
// team must be Attacker or Defender. Uses map.positions.dm_spawns[team], falling back to spawns[team].
Position randomSpawn(TeamEnum team);
} // namespace DeathmatchSpawn

} // namespace xbf::game
