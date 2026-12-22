#include "xbf/game/core/GameRoom.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/game/core/GameModeRegistry.h"

namespace xbf::game {

namespace {
std::unique_ptr<GameRoom> current;
}

GameRoom::GameRoom(GameModeEnum gameMode, int gameMapId)
: mGameMode(gameMode),
  mGameMapId(gameMapId),
  mActiveMode(GameModeRegistry::getMode(gameMode)) {}

void GameRoom::close() {
    if (mIsClosed) return;
    DroppedWeapons::clearAll();
    mIsClosed = true;
}

namespace GameRoomFactory {
void createRoom(GameModeEnum mode, int gameMapId) {
    if (current) current->close();
    current = std::make_unique<GameRoom>(mode, gameMapId);
}
} // namespace GameRoomFactory

GameRoom& gameroom() {
    if (!current) current = std::make_unique<GameRoom>(GameModeEnum::BombPlant, 0);
    return *current;
}

void resetGameRoom() {
    if (current) current->close();
    current.reset();
}

} // namespace xbf::game
