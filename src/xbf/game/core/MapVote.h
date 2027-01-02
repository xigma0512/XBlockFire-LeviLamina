#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/util/RoomId.h"

#include <optional>
#include <vector>

// After a match that has been played to its end, the people of the room vote for the next map (rooms.voteSeconds; 0 =
// the rotation). Three maps are offered: of the rotation, of all maps when that has fewer than four; never the one just
// played.
namespace xbf::game::MapVote {

void init(); // gameEvents::matchFinished starts one
void shutdown();

// How long the end of the match has to last for the vote; 0: there is none.
[[nodiscard]] int ticksNeeded(RoomId room);

struct Choice {
    int map, votes;
    bool own; // of the player who asks
};
// Empty: none, or not open (any more).
[[nodiscard]] std::vector<Choice> choices(Player const& player);
// Votes, or changes the vote. False: too late, or not one of the choices.
bool cast(Player const& player, int map);

// The result, once: the map with most votes, one of them by chance when several have as many. nullopt: there was no vote.
std::optional<int> takeResult(RoomId room);

} // namespace xbf::game::MapVote
