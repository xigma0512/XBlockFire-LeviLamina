#include "xbf/game/command/handlers/Rooms.h"

#include "xbf/api/Output.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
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

namespace xbf::game::RoomCommand {

std::optional<CommandResult> settingGamemode(std::string const& gamemode) {
    auto mode = parseGameMode(gamemode);
    if (!mode) return CommandResult{cat(FC::Gray, ">> ", FC::Red, "未知的遊戲模式"), 1};

    int mapId = gameroom().gameMapId();
    GameRoomFactory::createRoom(*mode, mapId);
    HudDriver::chat(cat(FC::Yellow, "遊戲模式 - ", FC::Green, gamemode));
    return CommandResult{cat(FC::Gray, ">> ", FC::Yellow, "設定遊戲模式為 ", FC::Green, gamemode), 0};
}

std::optional<CommandResult> settingMap(int mapId) {
    if (!MapRegister::hasMap(mapId)) return CommandResult{cat(FC::Gray, ">> ", FC::Red, "未知的地圖編號"), 1};

    auto const  map     = MapRegister::getMap(mapId); // copy: createRoom may invalidate nothing, but be safe
    auto const  modeNow = gameroom().gameMode();
    GameRoomFactory::createRoom(modeNow, mapId);
    // Original quirk kept: the chat text starts with a stray '$' (template literal `$${...}`).
    HudDriver::chat(cat("$", FC::Yellow, "遊戲地圖 - ", FC::Green, map.name));
    return CommandResult{cat(FC::Gray, ">> ", FC::Yellow, "設定遊戲地圖為 ", FC::Green, map.name), 0};
}

std::optional<CommandResult> forcestart() {
    PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
    HudDriver::chat(cat(FC::LightPurple, "遊戲已強制開始"));
    return CommandResult{cat(FC::Gray, ">> ", FC::LightPurple, "強制開始"), 0};
}

namespace {
// Changing sides during a match would show a player both teams' positions: the choice then counts from the next match.
// Admins, and players who are not in a team yet (joined late), can still change it at once.
void applyTeam(Player& player, std::optional<TeamEnum> team, bool byAdmin) {
    if (team) MemberManager::chooseTeam(player, *team);
    else MemberManager::clearChosenTeam(player);

    bool inLobby = PhaseManager::inLobby();
    bool canJoin = team && (byAdmin || MemberManager::getPlayerTeam(player) == TeamEnum::Spectator);
    if (!inLobby && !canJoin) {
        sendMessage(player, cat(FC::Yellow, L::translate("command.team_next_match")));
        return;
    }
    MemberManager::setPlayerTeam(player, team.value_or(TeamEnum::Spectator));
    if (team) HudDriver::chat(cat(FC::Yellow, L::translate("command.join_team", nameOf(player), toString(*team))));
}
} // namespace

std::optional<CommandResult> selectTeam(Player* executor, std::string const& team) {
    if (!executor) return CommandResult{cat(FC::Gray, ">> ", FC::Red, "請用玩家身分執行指令"), 1};

    auto parsed = parseTeam(team);
    if (!parsed && team != AUTO_TEAM) return CommandResult{cat(FC::Gray, ">> ", FC::Red, "未知的隊伍名稱"), 1};

    applyTeam(*executor, parsed, false);
    return std::nullopt;
}

std::optional<CommandResult> adminSelectTeam(std::vector<Player*> const& players, std::string const& team) {
    auto parsed = parseTeam(team);
    if (!parsed && team != AUTO_TEAM) return CommandResult{cat(FC::Gray, ">> ", FC::Red, "未知的隊伍名稱"), 1};

    for (auto* p : players) applyTeam(*p, parsed, true);
    return std::nullopt;
}

} // namespace xbf::game::RoomCommand

// ---- command parameter enums: registered under the original enum names ---------------------------------------
namespace xbf::game::RoomCommand {
// PORT-FIX: LL registers enum values in snake_case ("BombPlant" -> "bomb_plant"). "Bombplant" registers as
// "bombplant", and BDS matches enum values case-insensitively, so the original "BombPlant" input keeps working.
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

void report(CommandOutput& output, std::optional<CommandResult> const& result) {
    if (!result) return;
    if (result->status == 0) output.success(result->message);
    else output.error(result->message);
}

} // namespace

void registerCommands() {
    static bool registered = false;
    if (registered) return;
    registered = true;

    auto& registrar = ll::command::CommandRegistrar::getInstance(false);

    // PORT-FIX: names are registered with the same dotted, namespaced form as the original
    // ("xblockfire:setting.gamemode"); if the engine rejects a '.', rename here only.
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
                Actor* entity = origin.getEntity();
                Player* executor = (entity && entity->isPlayer()) ? static_cast<Player*>(entity) : nullptr;
                report(output, selectTeam(executor, toTeamString(p.team)));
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
}

} // namespace xbf::game::RoomCommand
