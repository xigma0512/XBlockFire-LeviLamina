#include "xbf/game/core/SmallLobby.h"

#include "xbf/api/Actors.h"
#include "xbf/api/ConfigFile.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

#include <cmath>
#include <format>

namespace xbf::game {

// data/lobby.json: where the platform of the small lobby is, and whether it has been built. Once built it is left as it
// is, also when it has been changed; `built` = false builds it again where there is no floor.
struct SavedLobby {
    int  version = 1;
    int  x = -800, y = 100, z = 0; // where who comes stands
    bool built = false;
};

namespace SmallLobby {

namespace {
constexpr int HALF        = 10; // the floor reaches this far from the middle
constexpr int WALL        = HALF + 1;
constexpr int WALL_HEIGHT = 4;
constexpr int INTERVAL    = 20;               // ticks
constexpr int FALLEN      = 8;                // below the floor
constexpr int AWAY        = 2 * (HALF + 2);   // from the middle

SavedLobby gSaved;
TaskId     gTask = kNoTask;

Vec3 middle() { return Vec3{(float)gSaved.x + 0.5f, (float)gSaved.y, (float)gSaved.z + 0.5f}; }

void fill(int x1, int y1, int z1, int x2, int y2, int z2, char const* block) {
    runCommand(std::format("fill {} {} {} {} {} {} {}", x1, y1, z1, x2, y2, z2, block));
}

// A floor with lamps in it, and an invisible wall around it.
void build() {
    auto [version, x, y, z, built] = gSaved;
    fill(x - HALF, y - 1, z - HALF, x + HALF, y - 1, z + HALF, "smooth_stone");
    for (int dx : {-HALF + 2, HALF - 2})
        for (int dz : {-HALF + 2, HALF - 2}) fill(x + dx, y - 1, z + dz, x + dx, y - 1, z + dz, "sea_lantern");
    int top = y + WALL_HEIGHT - 1;
    fill(x - WALL, y - 1, z - WALL, x + WALL, top, z - WALL, "barrier");
    fill(x - WALL, y - 1, z + WALL, x + WALL, top, z + WALL, "barrier");
    fill(x - WALL, y - 1, z - WALL, x - WALL, top, z + WALL, "barrier");
    fill(x + WALL, y - 1, z - WALL, x + WALL, top, z + WALL, "barrier");
}

// Only once its chunks are there: they would read as air, and the platform of somebody else would be built over.
void buildWhenMissing() {
    if (gSaved.built) return;
    BlockPos floor{gSaved.x, gSaved.y - 1, gSaved.z};
    if (!areChunksLoaded(0, floor, WALL)) return;
    if (auto type = blockTypeAt(0, floor); type == "minecraft:air") {
        build();
        xbf::logger().info("Small lobby: built at {} {} {}", gSaved.x, gSaved.y, gSaved.z);
    }
    gSaved.built = true;
    saveDataFile(gSaved, "lobby.json");
}

void bringBack() {
    Vec3 const at = middle();
    for (auto* player : MemberManager::getPlayers(kLobbyRoom)) {
        if (gameModeOf(*player) == GameMode::Creative) continue; // an admin who is building
        Vec3 pos = location(*player);
        if (pos.y < at.y - FALLEN || std::abs(pos.x - at.x) > AWAY || std::abs(pos.z - at.z) > AWAY)
            BodyPlacement::put(*player, at);
    }
}
} // namespace

void init() {
    loadDataFile(gSaved, "lobby.json");
    saveDataFile(gSaved, "lobby.json"); // there to be changed
    if (!MatchSettings::get().rooms.lobby) return;
    gTask = scheduler().runInterval(
        [loadingAsked = false]() mutable {
            if (!loadingAsked) { // the level is there by now; the area stays, so that nobody arrives in an unloaded one
                runCommand(std::format("tickingarea add circle {} {} {} 2 xblockfire_lobby true", gSaved.x, gSaved.y, gSaved.z));
                loadingAsked = true;
            }
            buildWhenMissing();
            bringBack();
        },
        INTERVAL
    );
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
}

Vec3 spawnOf(Room const& room) {
    if (room.id() == kLobbyRoom) return middle();
    Vec3 spawn = defaultSpawnLocation();
    spawn.z += (float)(room.id() * MapRegister::kRoomSpacing);
    return spawn;
}

} // namespace SmallLobby
} // namespace xbf::game
