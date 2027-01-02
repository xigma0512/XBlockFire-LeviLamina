#pragma once

#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockPos.h"

#include <map>
#include <string>
#include <vector>

namespace xbf::game {

struct Position {
    double x, y, z;
    [[nodiscard]] Vec3 toVec3() const { return Vec3{(float)x, (float)y, (float)z}; }
};

struct GameMapSpawns {
    std::vector<Position> Attacker;
    std::vector<Position> Defender;
    std::vector<Position> Spectator;
};

struct GameMapDmSpawns {
    std::vector<Position> Attacker;
    std::vector<Position> Defender;
};

struct GameMapPositions {
    GameMapSpawns   spawns;
    GameMapDmSpawns dm_spawns;
};

// The square of the world drawn by textures/ui/xbf_minimap/map_<id>.png: its north-west corner and side length in
// blocks. It is cut into Minimap::SIZE x Minimap::SIZE cells, so a cell is not a whole number of blocks. The margin
// of the picture is not part of it. Printed by tools/rp/gen_minimap.py; left out = no minimap.
struct MinimapArea {
    double originX = 0, originZ = 0;
    int    size = 0;
};

struct GameMapType {
    int              id;
    std::string      name;
    std::string      shortName; // in the sidebar, which has room for 9 letters
    std::string      author; // empty = not shown
    std::string      description;
    GameMapPositions positions;
    MinimapArea      minimap;
    // Ladders the original map has with nothing behind them to hold them (api/HeldBlocks.h). Left out = none.
    std::vector<BlockPos> heldLadders;
};

// The maps that can be played. Key = map id (1 was removed; the others keep their number); list order matters for spawn assignment
std::map<int, GameMapType> const& gameMaps();

} // namespace xbf::game
