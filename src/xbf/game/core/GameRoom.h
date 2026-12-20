#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/IGameMode.h"

#include <memory>
#include <vector>

namespace xbf::game {

// modules/core/GameRoom.ts
class GameRoom {
public:
    GameRoom(GameModeEnum gameMode, int gameMapId);

    [[nodiscard]] GameModeEnum gameMode() const { return mGameMode; }
    [[nodiscard]] int          gameMapId() const { return mGameMapId; }
    [[nodiscard]] IGameMode&   activeMode() const { return *mActiveMode; }

    // Cancels the mode's scheduler tasks (idempotent).
    void close();

private:
    GameModeEnum               mGameMode;
    int                        mGameMapId;
    std::shared_ptr<IGameMode> mActiveMode;
    std::vector<TaskId>        mModeTaskIds;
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
