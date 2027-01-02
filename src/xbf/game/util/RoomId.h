#pragma once

namespace xbf::game {

// Which room something belongs to. The layers below core know a room by this number only; core/Room.h has the room itself.
using RoomId = int;

inline constexpr RoomId kFirstRoom = 0; // there from the start; who is in no other room is here

} // namespace xbf::game
