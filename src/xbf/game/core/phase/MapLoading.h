#pragma once

#include "xbf/api/ChunkLoading.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/RoomId.h"

#include <optional>
#include <string>
#include <unordered_map>

namespace xbf::game {

// Of one room.
class MapLoading {
public:
    explicit MapLoading(RoomId room) : mRoom(room) {}

    // The players were just teleported to the map of a new match: the countdown waits until it has reached every client.
    void start();

    // Call once per tick before counting down. The text to show while somebody is still loading; nullopt = go on.
    std::optional<std::string> waitingText();

private:
    RoomId                                     mRoom;
    std::unordered_map<PlayerId, ChunkLoading> mPlayers;
    int                                        mTicks  = 0;
    bool                                       mActive = false;
};

} // namespace xbf::game
