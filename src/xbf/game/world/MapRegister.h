#pragma once

#include "xbf/game/settings/GameMaps.h"

#include <map>

namespace xbf::game {

// modules/world/MapRegister.ts
namespace MapRegister {

std::map<int, GameMapType> const& availableMaps();
bool                              hasMap(int mapId);
// TS throws "Cannot get map <id>."; PORT-FIX: logs the error and falls back to the first map instead.
GameMapType const& getMap(int mapId);

} // namespace MapRegister

} // namespace xbf::game
