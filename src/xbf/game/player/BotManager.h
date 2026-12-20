#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game::BotManager {

// Test bots: LeviLamina SimulatedPlayers with no behaviour. They are real Player objects, so they join the room,
// take a team, appear on the scoreboard, can be damaged / killed and respawn automatically like a player who
// pressed the respawn button. Bots are removed when the mod is disabled.

void init();
void shutdown();

// Spawns one bot at `pos` (default: the world spawn) and puts it in `team`. Returns the bot's name.
std::optional<std::string> add(TeamEnum team, std::optional<Vec3> const& pos = std::nullopt);

// Removes the bot named `name`. Returns false if no such bot exists.
bool remove(std::string const& name);

// Removes every bot (optionally only those in `team`). Returns the number removed.
int removeAll(std::optional<TeamEnum> team = std::nullopt);

// Names of the live bots, in spawn order.
std::vector<std::string> list();

bool isBot(Player const& player);

} // namespace xbf::game::BotManager
