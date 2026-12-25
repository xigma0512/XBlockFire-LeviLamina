#pragma once

#include "xbf/api/Server.h"

#include <vector>

namespace xbf::game::TeammateView {

// The dead see the match through the eyes of a living teammate, with what the teammate does with the item in the hand.
// Whoever chose to spectate has nothing to do with this.
//
// The game's own spectator mode cannot do it: no items in the hand, no hotbar, free flight. So the dead player is in
// adventure mode, hovers, cannot move or look around, and is taken along by the teammate:
//  - every tick the engine teleports the body, so that the server (chunks, sounds, distances) knows where it is
//  - in between, every 10 ms, only the client is moved on (movePlayerView), or the picture would jerk 20 times a second
// The middle hotbar slot holds a picture of the teammate's item. The resource pack animates it by properties of the player
// that holds it, so the teammate's are copied, and so is the health. The other slots are buttons: selecting one is the click.
//
// Without a living teammate the player flies freely in spectator mode, until there is one again.

void init(); // before PlayerEntry
void shutdown();

// The player is dead, for the rest of the round or until the respawn.
void start(Player& dead);
// Before the player gets into the fight or the lobby: takes back everything but the game mode. Does nothing for others.
void stop(Player& player);

// Between start() and stop(), also in free flight.
[[nodiscard]] bool isActive(Player const& player);
// Whose view the player sees; nullptr: the own.
[[nodiscard]] Player* watchedBy(Player const& player);

// ---- the list (ui/form/watch/) ----
[[nodiscard]] std::vector<Player*> choices(Player const& player); // living teammates
void                               choose(Player& player, PlayerId teammate); // does nothing when not among them (any more)
void                               listClosed(Player& player);

} // namespace xbf::game::TeammateView
