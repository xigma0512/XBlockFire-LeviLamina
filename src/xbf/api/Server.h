#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class Player;
class Actor;
class Level;
class Vec3;
class BlockSource;

namespace ll::io {
class Logger;
}

namespace xbf {

// Stable id of a player for the current session (ActorUniqueID raw value).
using PlayerId = std::int64_t;
// Stable id of an actor (ActorUniqueID raw value).
using ActorId = std::int64_t;

ll::io::Logger& logger();

Level* level();

PlayerId    idOf(Player const& player);
ActorId     actorIdOf(Actor const& actor);
std::string nameOf(Player const& player);
// Average round trip in ms; nullopt without a connection (simulated players).
[[nodiscard]] std::optional<int> pingOf(Player const& player);

Player* findPlayer(PlayerId id);
Player* findPlayerByName(std::string const& name);
Actor*  findActor(ActorId id);

// All online, fully joined (non-simulated included) players.
std::vector<Player*> allPlayers();

// Players in the given dimension id (0 = overworld).
std::vector<Player*> playersInDimension(int dimId);

BlockSource* blockSource(int dimId);

// Runs a command as the server console (permission Internal). Returns true on success.
bool runCommand(std::string const& command);
// Quotes a player name for use as a command target, e.g. "\"Some Name\"".
std::string target(Player const& player);

// World default spawn location (setworldspawn), block centre-ish like the Script API.
Vec3 defaultSpawnLocation();

} // namespace xbf
