#pragma once

#include "xbf/api/Server.h"

#include "xbf/game/util/RoomId.h"

#include <string>

namespace xbf::game {
class Room;
}

namespace xbf::game::Sidebar {

// The round as the heading, below it the map, the mode and the player's own ping. Different for every player.
void init();

// "第 3 回合" or "第 1 回合 加時賽" in its colors, empty without rounds (lobby, deathmatch).
std::string roundText(Room& room);

void update(Room& room);
void clear(RoomId room); // takes it off the screens of the room; update() shows it again
void forget(PlayerId id);
void leave(Player& player); // off this player's screen, who goes to another room
void shutdown();

} // namespace xbf::game::Sidebar
