#pragma once

#include "xbf/api/Server.h"

#include <optional>

namespace xbf::game::TeammateView {

// The dead see the match through the eyes of a living teammate, with what the teammate does with the item in the hand.
// Whoever chose to spectate has nothing to do with this.
//
// The game's own spectator mode cannot do it: no items in the hand, no hotbar, free flight. So the dead player is in
// adventure mode, hovers, cannot move or look around, and is taken along by the teammate:
//  - every tick the engine teleports the body, so that the server (chunks, sounds, distances) knows where it is
//  - in between, every 10 ms, only the client is moved on (movePlayerView), or the picture would jerk 20 times a second
// The hotbar is a picture of the teammate's, with the same slot selected. The resource pack animates the item in the hand by
// properties of the player that holds it, so the teammate's are copied, and so is the health. The use button goes to the next
// teammate, the mouse wheel to the next or the previous one.
//
// Before that, whoever has just died sees the place of the death for two seconds, as it was (the camera does not turn: it would
// give the enemy away). ui/hud/components/WatchHud darkens it. The use button skips the rest.
//
// Without a living teammate the player flies freely in spectator mode, until there is one again.

void init(); // before PlayerEntry
void shutdown();

// The player has just died there, and is dead for the rest of the round or until the respawn.
void die(Player& dead, Vec3 const& place);
// The same for somebody who was not in the fight: at once with a teammate's view.
void start(Player& dead);
// Before the player gets into the fight or the lobby: takes back everything but the game mode. Does nothing for others.
void stop(Player& player);

// Between die() or start() and stop(), also in free flight.
[[nodiscard]] bool isActive(Player const& player);
// Whose view the player sees; nullptr: the own.
[[nodiscard]] Player* watchedBy(Player const& player);

// Ticks since the player died, while the place of the death is shown.
[[nodiscard]] std::optional<int> deathAge(Player const& player);

} // namespace xbf::game::TeammateView
