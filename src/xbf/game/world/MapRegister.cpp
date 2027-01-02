#include "xbf/game/world/MapRegister.h"

#include "xbf/api/HeldBlocks.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/RoomId.h"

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

namespace {
GameMapType shifted(GameMapType map, int dz) {
    auto& at = map.positions;
    for (auto* list : {&at.spawns.Attacker, &at.spawns.Defender, &at.spawns.Spectator, &at.dm_spawns.Attacker, &at.dm_spawns.Defender})
        for (auto& position : *list) position.z += dz;
    map.minimap.originZ += dz;
    for (auto& cell : map.heldLadders) cell.z += dz;
    return map;
}
} // namespace

GameMapType const& getMap(int mapId, int slot) {
    GameMapType const& map = getMap(mapId);
    if (slot <= 0) return map;
    static std::map<std::pair<int, int>, GameMapType> copies; // by map and slot
    auto [it, isNew] = copies.try_emplace({map.id, slot});
    if (isNew) it->second = shifted(map, slot * kRoomSpacing);
    return it->second;
}

std::vector<BlockPos> heldLadders(std::map<int, GameMapType> const& maps) {
    std::vector<BlockPos> cells;
    for (auto const& [id, map] : maps) cells.insert(cells.end(), map.heldLadders.begin(), map.heldLadders.end());
    return cells;
}

void holdLadders() {
    std::vector<BlockPos> cells;
    for (int slot = 0; slot < kMaxRooms; ++slot) {
        for (auto const& [id, map] : availableMaps()) {
            auto const& copy = getMap(id, slot).heldLadders;
            cells.insert(cells.end(), copy.begin(), copy.end());
        }
    }
    HeldBlocks::hold(std::move(cells));
}

} // namespace xbf::game::MapRegister
