#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/util/RoomId.h"

// The vote for the next map (core/MapVote.h): three cards. Opens over the results; an item in the hotbar opens it again.
namespace xbf::game::VoteForm {

void start(RoomId room); // to everybody in the room
void end(RoomId room);   // closes it and takes the item back
void open(Player& player);

} // namespace xbf::game::VoteForm
