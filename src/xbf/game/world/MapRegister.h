#pragma once

#include "xbf/game/settings/GameMaps.h"

#include <map>
#include <vector>

namespace xbf::game {

namespace MapRegister {

std::map<int, GameMapType> const& availableMaps();
bool                              hasMap(int mapId);
// Unknown id: logs the error and falls back to the first map.
GameMapType const& getMap(int mapId);
// The held ladders of all these maps.
std::vector<BlockPos> heldLadders(std::map<int, GameMapType> const& maps);
// Hands those of the maps that can be played to api/HeldBlocks.h.
void holdLadders();

} // namespace MapRegister

} // namespace xbf::game
