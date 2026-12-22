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

    // Removes what lies on the ground (idempotent).
    void close();

private:
    GameModeEnum               mGameMode;
    int                        mGameMapId;
    std::shared_ptr<IGameMode> mActiveMode;
    bool                       mIsClosed = false;
};

namespace GameRoomFactory {
// Closes the current room and replaces it. Do not keep references returned by gameroom() across this call.
void createRoom(GameModeEnum mode, int gameMapId);
} // namespace GameRoomFactory

// Current room; lazily created as (BombPlant, map 0).
GameRoom& gameroom();

// Closes and drops the room (shutdown).
void resetGameRoom();

} // namespace xbf::game
