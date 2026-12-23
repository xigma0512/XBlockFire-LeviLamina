#pragma once

#include "xbf/game/settings/GameMaps.h"

#include <map>

namespace xbf::game {

namespace MapRegister {

std::map<int, GameMapType> const& availableMaps();
bool                              hasMap(int mapId);
// Unknown id: logs the error and falls back to the first map.
GameMapType const& getMap(int mapId);

} // namespace MapRegister

} // namespace xbf::game
