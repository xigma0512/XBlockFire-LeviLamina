#include "xbf/game/world/MapRegister.h"

#include "xbf/api/HeldBlocks.h"
#include "xbf/api/Server.h"

#include "ll/api/io/Logger.h"

namespace xbf::game::MapRegister {

std::map<int, GameMapType> const& availableMaps() { return gameMaps(); }

bool hasMap(int mapId) { return gameMaps().contains(mapId); }

GameMapType const& getMap(int mapId) {
    auto const& maps = gameMaps();
    auto        it   = maps.find(mapId);
    if (it != maps.end()) return it->second;
    logger().error("Cannot get map {}.", mapId);
    return maps.begin()->second;
}

std::vector<BlockPos> heldLadders(std::map<int, GameMapType> const& maps) {
    std::vector<BlockPos> cells;
    for (auto const& [id, map] : maps) cells.insert(cells.end(), map.heldLadders.begin(), map.heldLadders.end());
    return cells;
}

void holdLadders() { HeldBlocks::hold(heldLadders(availableMaps())); }

} // namespace xbf::game::MapRegister
