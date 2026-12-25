#include "xbf/game/core/GameRoom.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/world/MapRegister.h"

#include "xbf/api/ConfigFile.h"

namespace xbf::game {

// data/room.json. Not the mode: a deathmatch that an admin was trying out should not come back.
struct SavedRoom {
    int version = 1;
    int map     = -1;
};

namespace {
std::unique_ptr<GameRoom> current;
}

GameRoom::GameRoom(GameModeEnum gameMode, int gameMapId)
: mGameMode(gameMode),
  mGameMapId(gameMapId),
  mActiveMode(GameModeRegistry::getMode(gameMode)) {}

namespace GameRoomFactory {
void createRoom(GameModeEnum mode, int gameMapId) {
    DroppedWeapons::clearAll();
    bool newMap = current && current->gameMapId() != gameMapId;
    current     = std::make_unique<GameRoom>(mode, gameMapId);
    if (newMap) saveDataFile(SavedRoom{.map = gameMapId}, "room.json");
}

void createFirstRoom() {
    SavedRoom saved;
    loadDataFile(saved, "room.json");
    auto const& rotation = MatchSettings::get().mapRotation;
    int         map      = MapRegister::hasMap(saved.map) ? saved.map : rotation.empty() ? 0 : rotation.front();
    xbf::logger().info("Map: starts with {}", map);
    current = std::make_unique<GameRoom>(GameModeEnum::BombPlant, map);
}
} // namespace GameRoomFactory

GameRoom& gameroom() {
    if (!current) current = std::make_unique<GameRoom>(GameModeEnum::BombPlant, 0);
    return *current;
}

void resetGameRoom() {
    DroppedWeapons::clearAll();
    current.reset();
}

} // namespace xbf::game
