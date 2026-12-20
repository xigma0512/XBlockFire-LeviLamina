#pragma once

#include "mc/deps/core/math/Vec3.h"

#include <map>
#include <string>
#include <vector>

namespace xbf::game {

// types/GameMap.d.ts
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

struct GameMapType {
    int              id;
    std::string      name;
    std::string      description;
    GameMapPositions positions;
};

// settings/game_maps.ts (key = map id; list order matters for spawn assignment).
std::map<int, GameMapType> const& gameMaps();

} // namespace xbf::game
