#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/RoomId.h"

#include <optional>
#include <string>

namespace xbf::game {

class Room;

// The messages of the bar: those of one room do not show in another.
namespace UiStateManager {

// Per-player round-end banner (expires after 6 s except in RoundEnd/Gameover phases).
void setRoundEndMessage(Room& room, TeamEnum winner, bool isGameOver = false);
std::optional<std::string> getRoundEndMessage(Player const& player);

// Broadcast notification (default 5 s).
void setNotifyMessage(Room& room, std::string const& text, int duration = 5 * 20);
std::optional<std::string> getNotifyMessage(Player const& player);

// Phase of the round that has just begun, for everyone; apart from the notification, which may still be shown. Gone when
// the round ends.
void setPhaseMessage(RoomId room, std::string const& text, int duration);
std::optional<std::string> getPhaseMessage(RoomId room);

void forget(PlayerId player);
void clearState(RoomId room);
void clearState(); // all rooms

} // namespace UiStateManager

} // namespace xbf::game
