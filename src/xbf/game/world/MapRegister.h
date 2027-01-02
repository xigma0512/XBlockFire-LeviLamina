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
// Every room has its own copy of every map in the world, kRoomSpacing blocks further along z for each (tools/world/
// copy_rooms.py makes them). The places of the copy of this slot; slot 0 is the map where it was built.
inline constexpr int kRoomSpacing = 2048;
GameMapType const&   getMap(int mapId, int slot);
// The held ladders of all these maps.
std::vector<BlockPos> heldLadders(std::map<int, GameMapType> const& maps);
// Hands those of the maps that can be played, in every copy, to api/HeldBlocks.h.
void holdLadders();

} // namespace MapRegister

} // namespace xbf::game
