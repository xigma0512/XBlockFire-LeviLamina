#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

#include <cstdint>
#include <vector>

class Player;

// What the bots of a team know from their teammates, people too: who fights where. Apart for every room.
namespace xbf::game::BotTeam {

struct Contact {
    PlayerId      teammate, enemy;
    Vec3          at, enemyAt; // feet
    std::uint64_t since, last; // ticks
};

// This player sees that enemy there, or has hit them or been hit by them.
void report(Player& teammate, Player& enemy, Vec3 const& enemyAt);
// Those of the last seconds, also of teammates who have died since.
std::vector<Contact> const& contacts(RoomId room, TeamEnum team);
// Forgets the old ones. Every tick.
void update();
void clear(RoomId room);

// How many different enemies the team has seen around there.
int enemiesNear(RoomId room, TeamEnum team, Vec3 const& place, double radius);

} // namespace xbf::game::BotTeam
