#pragma once

#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/IGameMode.h"

#include <memory>

namespace xbf::game {

class GameRoom {
public:
    GameRoom(GameModeEnum gameMode, int gameMapId);

    [[nodiscard]] GameModeEnum gameMode() const { return mGameMode; }
    [[nodiscard]] int          gameMapId() const { return mGameMapId; }
    [[nodiscard]] IGameMode&   activeMode() const { return *mActiveMode; }

private:
    GameModeEnum               mGameMode;
    int                        mGameMapId;
    std::shared_ptr<IGameMode> mActiveMode;
};

namespace GameRoomFactory {
// Replaces the current room and removes what lies on its ground. Do not keep references returned by gameroom() across this call.
void createRoom(GameModeEnum mode, int gameMapId);
// The plugin starts: bomb plant on the map of the last time (data/room.json), else on the first one of the rotation.
void createFirstRoom();
} // namespace GameRoomFactory

// Current room; without createFirstRoom() bomb plant on map 0.
GameRoom& gameroom();

// Drops the room (shutdown).
void resetGameRoom();

} // namespace xbf::game
