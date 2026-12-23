#include "xbf/game/command/handlers/Rooms.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/Stopped.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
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

CommandResult settingGamemode(std::string const& gamemode) {
    auto mode = parseGameMode(gamemode);
    if (!mode) return CommandResult::fail("未知的遊戲模式");
    if (!PhaseManager::inLobby() || PhaseManager::isPhaseTransitioning())
        return CommandResult::fail("比賽進行中不能切換遊戲模式，請等比賽結束");

    GameRoomFactory::createRoom(*mode, gameroom().gameMapId());
    HudDriver::chat(cat(FC::Yellow, "遊戲模式 - ", FC::Green, gamemode));
    return CommandResult::ok(cat("設定遊戲模式為 ", FC::Green, gamemode));
}

CommandResult settingMap(int mapId) {
    if (!MapRegister::hasMap(mapId)) return CommandResult::fail("未知的地圖編號");
    if (!PhaseManager::inLobby() || PhaseManager::isPhaseTransitioning())
        return CommandResult::fail("比賽進行中不能切換地圖，請等比賽結束");

    auto const& map = MapRegister::getMap(mapId);
    GameRoomFactory::createRoom(gameroom().gameMode(), mapId);
    HudDriver::chat(cat(FC::Yellow, "遊戲地圖 - ", FC::Green, map.name));
    return CommandResult::ok(cat("設定遊戲地圖為 ", FC::Green, map.name));
}

CommandResult forcestart() {
    PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
    HudDriver::chat(cat(FC::LightPurple, "遊戲已強制開始"));
    return CommandResult{cat(FC::Gray, ">> ", FC::LightPurple, "強制開始")};
}

CommandResult forcestop() {
    if (PhaseManager::isPhaseTransitioning()) return CommandResult::fail("正在切換階段，請再試一次");
    if (PhaseManager::inLobby()) return CommandResult::fail("目前沒有進行中的比賽");

    PhaseManager::updatePhase(std::make_unique<StoppedPhase>());
    HudDriver::chat(cat(FC::LightPurple, "遊戲已強制停止"));
    return CommandResult{cat(FC::Gray, ">> ", FC::LightPurple, "強制停止")};
}

namespace {
std::string teamName(TeamEnum team) { return L::translate(cat("team.", toString(team))); }

// When a choice of team counts.
enum class TeamChange { Now, NextLife, Stays, NextMatch };

std::string changeKey(TeamChange change) {
    switch (change) {
    case TeamChange::Now: return "now";
    case TeamChange::NextLife: return gameroom().gameMode() == GameModeEnum::BombPlant ? "next_round" : "next_respawn";
    case TeamChange::Stays: return "stays";
    case TeamChange::NextMatch: return "next_match";
    }
    return "now";
}

// Changing sides during a match would show a player both teams' positions: the choice then counts from the next match.
// Players who have not been in a team yet (watched from the start, joined late) can still get into one, and admins can
// move everybody: whoever is fighting changes sides with the next life, and stops at once to watch.
TeamChange applyTeam(Player& player, std::optional<TeamEnum> team, bool byAdmin) {
    if (team) MemberManager::chooseTeam(player, *team);
    else MemberManager::clearChosenTeam(player);

    bool inLobby = PhaseManager::inLobby() && !PhaseManager::isPhaseTransitioning(); // not once the teams are drawn
    bool over    = PhaseManager::getPhase().phaseId().ends_with(".gameover");
    bool canJoin = team && !over && (byAdmin || !MemberManager::hasPlayed(player));
    if (!inLobby && !canJoin) {
        sendMessage(player, cat(FC::Yellow, L::translate("command.team_next_match")));
        return TeamChange::NextMatch;
    }

    if (!inLobby && MemberManager::isFighting(player)) {
        if (*team == TeamEnum::Spectator) {
            PhaseHelpers::withdraw(player);
        } else {
            bool stays  = *team == MemberManager::getPlayerTeam(player);
            auto change = stays ? TeamChange::Stays : TeamChange::NextLife;
            MemberManager::setPendingTeam(player, stays ? std::nullopt : team);
            sendMessage(player, cat(FC::Yellow, L::translate("command.moved." + changeKey(change), teamName(*team))));
            return change;
        }
    }
    MemberManager::setPlayerTeam(player, team.value_or(TeamEnum::Spectator));
    if (team) HudDriver::chat(cat(FC::Yellow, L::translate("command.join_team", nameOf(player), teamName(*team))));
    return TeamChange::Now;
}
} // namespace

std::optional<CommandResult> selectTeam(Player* executor, std::string const& team) {
    if (!executor) return CommandResult::fail(L::translate("command.players_only"));

    auto parsed = parseTeam(team);
    if (!parsed && team != AUTO_TEAM) return CommandResult::fail(L::translate("command.unknown_team"));

    applyTeam(*executor, parsed, false);
    return std::nullopt;
}

CommandResult adminSelectTeam(std::vector<Player*> const& players, std::string const& team) {
    auto parsed = parseTeam(team);
    if (!parsed && team != AUTO_TEAM) return CommandResult::fail(L::translate("command.unknown_team"));
    if (players.empty()) return CommandResult::fail(L::translate("command.no_player"));

    std::map<TeamChange, std::string> names;
    for (auto* p : players) {
        auto& list  = names[applyTeam(*p, parsed, true)];
        list       += (list.empty() ? "" : ", ") + nameOf(*p);
    }

    std::string text;
    for (auto const& [change, list] : names) {
        text += cat(text.empty() ? "" : "\n", FC::Yellow);
        text += L::translate("command.admin_team." + changeKey(change), list, parsed ? teamName(*parsed) : L::translate("team.auto"));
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
    static bool registered = false;
    if (registered) return;
    registered = true;

    auto& registrar = ll::command::CommandRegistrar::getInstance(false);

    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:setting.gamemode",
            "設定遊戲模式",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload<SettingGamemodeParam>().required("mode").execute(
            [](CommandOrigin const&, CommandOutput& output, SettingGamemodeParam const& p) {
                std::string mode = p.mode == GameModeParam::Bombplant ? "BombPlant" : "Deathmatch";
                report(output, settingGamemode(mode));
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
            [](CommandOrigin const&, CommandOutput& output, SettingGamemapParam const& p) {
                report(output, settingMap(p.map_id));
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
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:forcestart",
            "強制開始遊戲",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload().execute([](CommandOrigin const&, CommandOutput& output) { report(output, forcestart()); });
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:forcestop",
            "強制停止遊戲",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload().execute([](CommandOrigin const&, CommandOutput& output) { report(output, forcestop()); });
    }
}

} // namespace xbf::game::RoomCommand
