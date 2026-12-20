#include "xbf/game/ui/form/lobby/LobbyMenu.h"

#include "xbf/api/Output.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/form/common/TabbedActionForm.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/world/MapRegister.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

#include <array>
#include <vector>

namespace xbf::game::LobbyMenu {

namespace {

enum class LobbyMenuAction { select_team, select_map, select_mode, force_start, admin_select_player };

constexpr std::array<TeamEnum, 3> kAllTeams = {TeamEnum::Attacker, TeamEnum::Defender, TeamEnum::Spectator};

// runPlayerCommand(player, 'xblockfire:...'): the original runs the custom command as the player. Natively the
// command handlers are called directly after the same permission check the command registration enforces
// (PORT-FIX: no command-string round trip). Failures are shown in red like the original catch block.
void runPlayerCommand(
    Player&                                       player,
    CommandPermissionLevel                        required,
    std::function<std::optional<RoomCommand::CommandResult>()> fn
) {
    if (player.getCommandPermissionLevel() < required) {
        sendMessage(player, cat(FC::Red, "You do not have permission to run this command"));
        return;
    }
    auto result = fn();
    if (result && result->status != 0) sendMessage(player, cat(FC::Red, result->message));
}

void openAdminTeamMenu(Player& player, std::string const& targetName) {
    ll::form::SimpleForm form{"Set Player Team", "Target: " + targetName};
    for (auto team : kAllTeams) form.appendButton(toString(team));

    PlayerId viewerId = idOf(player);
    form.sendTo(player, [viewerId, targetName](Player&, int selection, ll::form::FormCancelReason) {
        if (selection < 0 || (size_t)selection >= kAllTeams.size()) return;
        std::string team = toString(kAllTeams[(size_t)selection]);

        auto* viewer = findPlayer(viewerId);
        if (!viewer) return;
        runPlayerCommand(*viewer, CommandPermissionLevel::GameDirectors, [&]() {
            std::vector<Player*> targets;
            if (auto* t = findPlayerByName(targetName)) targets.push_back(t);
            return RoomCommand::adminSelectTeam(targets, team);
        });
    });
}

void openAdminPlayerMenu(Player& player) {
    std::vector<std::string> names;
    for (auto* p : MemberManager::getPlayers()) names.push_back(nameOf(*p));

    ll::form::SimpleForm form{"Set Player Team", "Choose a target player."};
    for (auto const& n : names) form.appendButton(n);

    PlayerId viewerId = idOf(player);
    form.sendTo(player, [viewerId, names](Player&, int selection, ll::form::FormCancelReason) {
        if (selection < 0 || (size_t)selection >= names.size()) return;
        auto* viewer = findPlayer(viewerId);
        if (!viewer) return;
        auto* target = findPlayerByName(names[(size_t)selection]);
        if (!target) return;
        openAdminTeamMenu(*viewer, nameOf(*target));
    });
}

} // namespace

void open(Player& player, std::string const& tabId) {
    TabbedActionForm<LobbyMenuAction> form;
    form.title("Game Menu").body("Choose an action.");

    form.tab("team", "Team");
    form.tab("map", "Map");
    form.tab("mode", "Mode");
    form.tab("admin", "Admin");

    for (auto team : kAllTeams) {
        form.button("team", {toString(team), "", LobbyMenuAction::select_team, std::string(toString(team))});
    }

    for (auto const& [mapId, map] : MapRegister::availableMaps()) {
        form.button(
            "map",
            {map.name + "\n" + map.description, "", LobbyMenuAction::select_map, std::to_string(mapId)}
        );
    }

    for (auto mode : kAllGameModes) {
        form.button("mode", {toString(mode), "", LobbyMenuAction::select_mode, std::string(toString(mode))});
    }

    form.button("admin", {"Force Start", "", LobbyMenuAction::force_start, std::nullopt});
    form.button("admin", {"Set Player Team", "", LobbyMenuAction::admin_select_player, std::nullopt});

    form.show(player, tabId, [](Player& p, TabbedActionFormResult<LobbyMenuAction> const& response) {
        if (response.canceled || !response.action) return;
        std::string value = response.value.value_or("");

        switch (*response.action) {
        case LobbyMenuAction::select_team:
            runPlayerCommand(p, CommandPermissionLevel::Any, [&]() { return RoomCommand::selectTeam(&p, value); });
            break;
        case LobbyMenuAction::select_map:
            runPlayerCommand(p, CommandPermissionLevel::GameDirectors, [&]() {
                return RoomCommand::settingMap(std::atoi(value.c_str()));
            });
            break;
        case LobbyMenuAction::select_mode:
            runPlayerCommand(p, CommandPermissionLevel::GameDirectors, [&]() {
                return RoomCommand::settingGamemode(value);
            });
            break;
        case LobbyMenuAction::force_start:
            runPlayerCommand(p, CommandPermissionLevel::GameDirectors, [&]() { return RoomCommand::forcestart(); });
            break;
        case LobbyMenuAction::admin_select_player: openAdminPlayerMenu(p); break;
        }
    });
}

} // namespace xbf::game::LobbyMenu
