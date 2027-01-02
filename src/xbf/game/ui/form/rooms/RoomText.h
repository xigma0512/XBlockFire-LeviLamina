#pragma once

#include <string>

// How a room is described in the list of rooms and in the admin menu.
namespace xbf::game {
class Room;
}

namespace xbf::game::RoomText {

std::string name(Room& room);  // number, mode and map
std::string state(Room& room); // waiting, counting down, playing with the score, voting; coloured
std::string people(Room& room); // "x/max people · state"
int         bots(Room& room);

} // namespace xbf::game::RoomText
