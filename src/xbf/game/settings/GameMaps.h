#pragma once

#include "mc/deps/core/math/Vec3.h"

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

// The part of the world drawn by textures/ui/xbf_minimap/map_<id>.png: MINIMAP_SIZE x MINIMAP_SIZE cells of
// `blocksPerCell` blocks from the north-west corner. Printed by tools/rp/gen_minimap.py; left out = no minimap.
struct MinimapArea {
    int originX = 0, originZ = 0, blocksPerCell = 0;
};

struct GameMapType {
    int              id;
    std::string      name;
    std::string      shortName; // in the sidebar, which has room for 9 letters
    std::string      author; // empty = not shown
    std::string      description;
    GameMapPositions positions;
    MinimapArea      minimap;
    bool             disabled = false; // taken out for now: as if it were not in the list
};

// The maps that can be played. Key = map id (1 was removed; the others keep their number); list order matters for spawn assignment
std::map<int, GameMapType> const& gameMaps();

} // namespace xbf::game
