#include "xbf/game/command/handlers/Rooms.h"

#include "xbf/api/Actors.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/Stopped.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandSelector.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/world/actor/player/Player.h"

#include <map>

namespace xbf::game::RoomCommand {

CommandResult settingGamemode(Room& room, std::string const& gamemode) {
    auto mode = parseGameMode(gamemode);
    if (!mode) return CommandResult::fail(L::translate("command.unknown_mode"));
    if (!room.phases().inLobby() || room.phases().isPhaseTransitioning())
        return CommandResult::fail(L::translate("command.mode_in_match"));

    room.change(*mode, room.gameMapId());
    auto name = L::translate(cat("mode.", toString(*mode)));
    Chat::announce(cat(FC::Yellow, L::translate("command.mode_changed", name)));
    return CommandResult::ok(L::translate("command.mode_set", name));
}

CommandResult settingMap(Room& room, int mapId) {
    if (!MapRegister::hasMap(mapId)) return CommandResult::fail(L::translate("command.unknown_map"));
    if (!room.phases().inLobby() || room.phases().isPhaseTransitioning())
        return CommandResult::fail(L::translate("command.map_in_match"));

    auto const& map = MapRegister::getMap(mapId);
    room.change(room.gameMode(), mapId);
    Chat::announce(cat(FC::Yellow, L::translate("command.map_changed", map.name)));
    return CommandResult::ok(L::translate("command.map_set", map.name));
}

CommandResult forcestart(Room& room) {
    if (room.phases().isPhaseTransitioning()) return CommandResult::fail(L::translate("command.transitioning"));
    if (!room.phases().inLobby()) {
        room.phases().updatePhase(std::make_unique<StoppedPhase>(true));
        Chat::announce(cat(FC::LightPurple, L::translate("command.force_restarted")));
        return CommandResult{cat(FC::Gray, ">> ", FC::LightPurple, L::translate("command.force_restart"))};
    }

    room.phases().updatePhase(room.activeMode().createForceStartPhase());
    Chat::announce(cat(FC::LightPurple, L::translate("command.force_started")));
    return CommandResult{cat(FC::Gray, ">> ", FC::LightPurple, L::translate("command.force_start"))};
}

CommandResult forcestop(Room& room) {
    if (room.phases().isPhaseTransitioning()) return CommandResult::fail(L::translate("command.transitioning"));
    if (room.phases().inLobby()) return CommandResult::fail(L::translate("command.no_match"));

    room.phases().updatePhase(std::make_unique<StoppedPhase>());
    Chat::announce(cat(FC::LightPurple, L::translate("command.force_stopped")));
    return CommandResult{cat(FC::Gray, ">> ", FC::LightPurple, L::translate("command.force_stop"))};
}

namespace {
std::string teamName(TeamEnum team) { return L::translate(cat("team.", toString(team))); }
} // namespace

std::optional<CommandResult> selectTeam(Player* executor, std::string const& team) {
    if (!executor) return CommandResult::fail(L::translate("command.players_only"));

    auto parsed = parseTeam(team);
    if (!parsed && team != AUTO_TEAM) return CommandResult::fail(L::translate("command.unknown_team"));

    TeamSelection::apply(*executor, parsed, false);
    return std::nullopt;
}

CommandResult adminSelectTeam(std::vector<Player*> const& players, std::string const& team) {
    auto parsed = parseTeam(team);
    if (!parsed && team != AUTO_TEAM) return CommandResult::fail(L::translate("command.unknown_team"));
    if (players.empty()) return CommandResult::fail(L::translate("command.no_player"));

    std::map<std::pair<TeamSelection::TeamChange, std::string>, std::string> names; // by what they are told
    for (auto* p : players) {
        auto  change = TeamSelection::apply(*p, parsed, true);
        auto& list   = names[{change, TeamSelection::changeKey(Rooms::of(*p), change)}];
        list        += (list.empty() ? "" : ", ") + nameOf(*p);
    }

    std::string text;
    for (auto const& [change, list] : names) {
        text += cat(text.empty() ? "" : "\n", FC::Yellow);
        text += L::translate("command.admin_team." + change.second, list, parsed ? teamName(*parsed) : L::translate("team.auto"));
    }
    return CommandResult::ok(text);
}

} // namespace xbf::game::RoomCommand

// ---- command parameter enums --------------------------------------------------------------------------------
namespace xbf::game::RoomCommand {
// LL registers enum values in snake_case ("BombPlant" -> "bomb_plant"). "Bombplant" registers as "bombplant", and BDS
// matches enum values case-insensitively, so "BombPlant" works as input.
enum class GameModeParam { Bombplant, Deathmatch };
enum class TeamParam { Attacker, Defender, Spectator, Auto };
} // namespace xbf::game::RoomCommand

template <>
struct ll::command::enum_name<xbf::game::RoomCommand::GameModeParam> {
    static constexpr char const* value = "xblockfire:enum.gamemode";
};
template <>
struct ll::command::enum_name<xbf::game::RoomCommand::TeamParam> {
    static constexpr char const* value = "xblockfire:enum.team";
};

namespace xbf::game::RoomCommand {

struct SettingGamemodeParam {
    GameModeParam mode;
};
struct SettingGamemapParam {
    int map_id;
};
struct SelectTeamParam {
    TeamParam team;
};
struct AdminSelectTeamParam {
    CommandSelector<Player> player;
    TeamParam               team;
};

namespace {

// Of who has typed the command; of the console the first one.
Room& roomOf(CommandOrigin const& origin) {
    auto* player = asPlayer(origin.getEntity());
    return player ? Rooms::of(*player) : Rooms::get(kFirstRoom);
}

std::string toTeamString(TeamParam t) {
    switch (t) {
    case TeamParam::Attacker: return "Attacker";
    case TeamParam::Defender: return "Defender";
    case TeamParam::Spectator: return "Spectator";
    case TeamParam::Auto: return AUTO_TEAM;
    }
    return "Spectator";
}

} // namespace

void registerCommands() {
    auto& registrar = ll::command::CommandRegistrar::getInstance(false);

    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:setting.gamemode",
            "設定遊戲模式",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload<SettingGamemodeParam>().required("mode").execute(
            [](CommandOrigin const& origin, CommandOutput& output, SettingGamemodeParam const& p) {
                std::string mode = p.mode == GameModeParam::Bombplant ? "BombPlant" : "Deathmatch";
                report(output, settingGamemode(roomOf(origin), mode));
            }
        );
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:setting.gamemap",
            "設定遊戲地圖",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload<SettingGamemapParam>().required("map_id").execute(
            [](CommandOrigin const& origin, CommandOutput& output, SettingGamemapParam const& p) {
                report(output, settingMap(roomOf(origin), p.map_id));
            }
        );
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:select_team",
            "選擇隊伍",
            CommandPermissionLevel::Any,
            CommandFlagValue::None
        );
        cmd.overload<SelectTeamParam>().required("team").execute(
            [](CommandOrigin const& origin, CommandOutput& output, SelectTeamParam const& p) {
                report(output, selectTeam(asPlayer(origin.getEntity()), toTeamString(p.team)));
            }
        );
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:admin.select_team",
            "[管理員] 選擇隊伍",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload<AdminSelectTeamParam>().required("player").required("team").execute(
            [](CommandOrigin const& origin, CommandOutput& output, AdminSelectTeamParam const& p) {
                std::vector<Player*> players;
                for (auto* pl : p.player.results(origin)) players.push_back(pl);
                report(output, adminSelectTeam(players, toTeamString(p.team)));
            }
        );
    }
    {
        // In a match the hotbar has no room for the clock.
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:admin",
            "[管理員] 開啟管理員選單",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload().execute([](CommandOrigin const& origin, CommandOutput& output) {
            if (auto* player = asPlayer(origin.getEntity())) gameEvents::adminMenuRequested().emit(*player);
            else report(output, CommandResult::fail(L::translate("command.players_only")));
        });
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:forcestart",
            "強制開始遊戲",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload().execute([](CommandOrigin const& origin, CommandOutput& output) { report(output, forcestart(roomOf(origin))); });
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:forcestop",
            "強制停止遊戲",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload().execute([](CommandOrigin const& origin, CommandOutput& output) { report(output, forcestop(roomOf(origin))); });
    }
}

} // namespace xbf::game::RoomCommand
