#include "xbf/game/world/MapRegister.h"

#include "xbf/api/Server.h"

#include "ll/api/io/Logger.h"

namespace xbf::game::MapRegister {

std::map<int, GameMapType> const& availableMaps() { return gameMaps(); }

bool hasMap(int mapId) { return gameMaps().contains(mapId); }

GameMapType const& getMap(int mapId) {
    auto const& maps = gameMaps();
    auto        it   = maps.find(mapId);
    if (it != maps.end()) return it->second;
    // PORT-FIX: original throws Error(`Cannot get map ${mapId}.`); no exceptions here.
    logger().error("Cannot get map {}.", mapId);
    return maps.begin()->second;
}

} // namespace xbf::game::MapRegister
