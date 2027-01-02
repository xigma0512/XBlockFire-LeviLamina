#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/command/CommandResult.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game {
class Room;
}

namespace xbf::game::RoomCommand {

CommandResult settingGamemode(Room& room, std::string const& gamemode);
CommandResult settingMap(Room& room, int mapId);
CommandResult forcestart(Room& room);
CommandResult forcestop(Room& room);

// Rooms are numbered from 1 for people (id + 1).
CommandResult listRooms();
CommandResult addRoom(std::string const& gamemode, int mapId);
CommandResult joinRoom(std::vector<Player*> const& players, int number);
CommandResult removeRoom(int number);
// Of a player who wants to play (core/Matchmaking.h).
CommandResult quickJoin(Player& player);
CommandResult enterRoom(Player& player, int number, bool spectate);
CommandResult leaveRoom(Player& player);

// Team name for "no choice": the player is put into a team when the match starts.
inline constexpr char const* AUTO_TEAM = "Auto";
// `executor` may be null (non-player origin).
std::optional<CommandResult> selectTeam(Player* executor, std::string const& team);
// The answer says for each player when it takes effect.
CommandResult adminSelectTeam(std::vector<Player*> const& players, std::string const& team);

// Registers the xblockfire:* custom commands.
void registerCommands();

} // namespace xbf::game::RoomCommand
