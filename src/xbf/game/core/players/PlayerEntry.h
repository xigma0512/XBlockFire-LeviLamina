#pragma once

class Player;

namespace xbf::game {
class Room;
}

namespace xbf::game::PlayerEntry {

// Players come and go: takes them into the room (MemberManager), tells the others, and puts them where they belong,
// into the lobby or to the spectators of the running match. Subscribes worldLoad / playerJoin / playerLeave.
void init();
// Also empties the room.
void shutdown();

// Into another room: to its spectators when a match runs there, into the lobby otherwise.
void move(Player& player, Room& room);

} // namespace xbf::game::PlayerEntry
