#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class Player;
class Actor;
class Level;
class Vec3;
class BlockPos;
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
bool        isOperator(Player& player); // may use the commands of the admins
std::string xuidOf(Player const& player); // empty without a Microsoft account (offline, simulated players)
// Round trip in ms, the average if the transport keeps one; nullopt without a connection (simulated players).
[[nodiscard]] std::optional<int> pingOf(Player const& player);
std::string                      connectionInfo(Player const& player); // both values as BDS reports them, for the log

Player* findPlayer(PlayerId id);
Player* findPlayerByName(std::string const& name);
Actor*  findActor(ActorId id);

// Everybody on the server: also simulated players, and those whose client is still loading (no playerJoin yet).
std::vector<Player*> allPlayers();

// Players in the given dimension id (0 = overworld).
std::vector<Player*> playersInDimension(int dimId);

BlockSource* blockSource(int dimId);
std::string  blockTypeAt(int dimId, BlockPos const& pos); // e.g. "minecraft:stone"

// Runs a command as the server console (permission Internal). Returns true on success.
bool runCommand(std::string const& command);
// Whether the dead respawn at once, without the death screen (game rule doImmediateRespawn, saved with the world).
void setImmediateRespawn(bool on);
// How many blocks of a chunk section get a random tick (game rule randomTickSpeed, saved with the world); 0: none, so
// grass, copper and plants stay as they are.
void setRandomTickSpeed(int speed);
// Quotes a player name for use as a command target, e.g. "\"Some Name\"".
std::string target(Player const& player);

// World default spawn location (setworldspawn).
Vec3 defaultSpawnLocation();

} // namespace xbf
