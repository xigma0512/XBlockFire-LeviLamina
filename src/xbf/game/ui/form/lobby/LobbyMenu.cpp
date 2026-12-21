#include "xbf/game/ui/form/lobby/LobbyMenu.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/game/command/handlers/Bots.h"
#include "xbf/game/command/handlers/DebugWeapons.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/form/common/TabbedActionForm.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

#include <array>
#include <functional>
#include <vector>

namespace xbf::game::LobbyMenu {

// The lobby menu is one tabbed form (the resource pack's server_form.json layout, same as the shop). Every
// button has an icon, the current selection is marked, and after an action the menu re-opens on the same tab
// with the new state, so the player never drops out of the flow. Sub-pages (choosing a player's team) use the
// same layout with a back button.

namespace {

enum class Action { select_team, select_map, select_mode, force_start, edit_player, add_bot, clear_bots, remove_bot, give_weapon, clear_weapons };

constexpr std::array<TeamEnum, 3> kAllTeams = {TeamEnum::Attacker, TeamEnum::Defender, TeamEnum::Spectator};

// ---- icons (vanilla textures + the pack's own item textures) ----
constexpr char const* ICON_SPECTATOR   = "textures/items/ender_eye";
constexpr char const* ICON_ATTACKER    = "textures/items/c4";
constexpr char const* ICON_AUTO        = "textures/items/compass_item";
constexpr char const* ICON_DEFENDER    = "textures/items/defuser";
constexpr char const* ICON_MAP         = "textures/items/map_filled";
constexpr char const* ICON_BOMBPLANT   = "textures/items/c4";
constexpr char const* ICON_DEATHMATCH  = "textures/items/gun/ak47";
constexpr char const* ICON_FORCE_START = "textures/items/clock_item";
constexpr char const* ICON_BOT         = "textures/items/armor_stand";
constexpr char const* ICON_CLEAR       = "textures/blocks/barrier";
constexpr char const* ICON_BACK        = "textures/items/arrow";

char const* teamIcon(TeamEnum team) {
    switch (team) {
    case TeamEnum::Attacker: return ICON_ATTACKER;
    case TeamEnum::Defender: return ICON_DEFENDER;
    case TeamEnum::Spectator: return ICON_SPECTATOR;
    }
    return ICON_SPECTATOR;
}

std::string teamName(TeamEnum team) { return L::translate(std::string("team.") + toString(team)); }
std::string modeName(GameModeEnum mode) { return L::translate(std::string("mode.") + toString(mode)); }
std::string coloredTeam(TeamEnum team) { return cat(teamColor(team), teamName(team), FC::Reset); }

// Second label line: "current" marker or a dim hint.
std::string currentLine(bool current, std::string const& otherwise = "") {
    return current ? cat(FC::Green, L::translate("menu.current")) : cat(FC::Gray, otherwise);
}

bool isAdmin(Player& player) { return player.getCommandPermissionLevel() >= CommandPermissionLevel::GameDirectors; }

std::optional<TeamEnum> teamOf(Player& player) {
    if (!MemberManager::includePlayer(player)) return std::nullopt;
    return MemberManager::getPlayerTeam(player);
}

// The team that is marked as the current one: outside a match what the player chose, which may be nothing.
std::optional<TeamEnum> shownTeam(Player& player) {
    return PhaseManager::inLobby() ? MemberManager::chosenTeam(player) : teamOf(player);
}

std::string shownTeamName(std::optional<TeamEnum> team) {
    return team ? coloredTeam(*team) : cat(FC::White, L::translate("menu.team.unselected"));
}

std::size_t countTeam(TeamEnum team) { return MemberManager::getPlayers({.team = team}).size(); }

// Runs a room / bot handler after the permission check its command registration enforces. Failures are always
// shown; success messages only when `showSuccess` (room handlers already announce themselves in chat).
bool run(
    Player&                                                    player,
    CommandPermissionLevel                                     required,
    std::function<std::optional<RoomCommand::CommandResult>()> fn,
    bool                                                       showSuccess = false
) {
    if (player.getCommandPermissionLevel() < required) {
        sendMessage(player, cat(FC::Red, L::translate("menu.no_permission")));
        return false;
    }
    auto result = fn();
    if (!result) return true;
    if (result->status != 0) sendMessage(player, cat(FC::Red, result->message));
    else if (showSuccess && !result->message.empty()) sendMessage(player, result->message);
    return result->status == 0;
}

void reopen(PlayerId id, std::string const& tab) {
    if (auto* p = findPlayer(id)) open(*p, tab);
}

// ---- sub-page: set one player's team ----
void openPlayerTeamPage(Player& viewer, std::string const& targetName) {
    auto* target  = findPlayerByName(targetName);
    auto  current = target ? shownTeam(*target) : std::nullopt;

    TabbedActionForm<Action> form;
    form.title(L::translate("menu.player.title"));
    form.tab(
        "player",
        targetName,
        L::translate("menu.player.body", targetName, target ? shownTeamName(current) : std::string("-"))
    );
    for (auto team : kAllTeams) {
        form.button("player", {cat(teamColor(team), teamName(team), "\n", currentLine(current == team)), teamIcon(team), Action::select_team, std::string(toString(team))});
    }
    form.button("player", {cat(FC::White, L::translate("team.auto"), "\n", currentLine(target && !current, L::translate("menu.team.auto.sub"))), ICON_AUTO, Action::select_team, std::string(RoomCommand::AUTO_TEAM)});
    form.button("player", {cat(FC::White, L::translate("menu.back")), ICON_BACK, Action::edit_player, std::nullopt});

    PlayerId viewerId = idOf(viewer);
    form.show(viewer, "player", [viewerId, targetName](Player& p, TabbedActionFormResult<Action> const& r) {
        if (r.canceled || !r.action) return;
        if (*r.action == Action::select_team && r.value) {
            run(p, CommandPermissionLevel::GameDirectors, [&]() -> std::optional<RoomCommand::CommandResult> {
                auto* t = findPlayerByName(targetName);
                if (!t) return RoomCommand::CommandResult{cat(FC::Red, L::translate("menu.player.gone", targetName)), 1};
                return RoomCommand::adminSelectTeam({t}, *r.value);
            });
        }
        reopen(viewerId, "admin");
    });
}

} // namespace

void open(Player& player, std::string const& tabId) {
    bool admin    = isAdmin(player);
    auto myTeam   = shownTeam(player);
    auto& room    = gameroom();
    int   mapId   = room.gameMapId();
    auto  mode    = room.gameMode();
    auto  adminHint = admin ? std::string() : "\n" + cat(FC::Gray, L::translate("menu.admin_only"));

    TabbedActionForm<Action> form;
    form.title(L::translate("menu.title"));

    std::size_t undecided = 0; // in the lobby they are listed as spectators
    if (PhaseManager::inLobby()) {
        for (auto* p : MemberManager::getPlayers()) undecided += !MemberManager::chosenTeam(*p);
    }

    // ---- team ----
    form.tab(
        "team",
        L::translate("menu.tab.team"),
        L::translate(
            "menu.team.body",
            shownTeamName(myTeam),
            countTeam(TeamEnum::Attacker),
            countTeam(TeamEnum::Defender),
            countTeam(TeamEnum::Spectator) - undecided,
            undecided
        )
    );
    for (auto team : kAllTeams) {
        auto members = std::to_string(countTeam(team) - (team == TeamEnum::Spectator ? undecided : 0));
        form.button(
            "team",
            {cat(teamColor(team), teamName(team), "\n", currentLine(myTeam == team, L::translate("menu.team.members", members))),
             teamIcon(team),
             Action::select_team,
             std::string(toString(team))}
        );
    }
    form.button(
        "team",
        {cat(FC::White, L::translate("team.auto"), "\n", currentLine(!myTeam, L::translate("menu.team.auto.sub"))),
         ICON_AUTO,
         Action::select_team,
         std::string(RoomCommand::AUTO_TEAM)}
    );

    // ---- map ----
    std::string mapBody;
    if (MapRegister::hasMap(mapId)) {
        auto const& map = MapRegister::getMap(mapId);
        mapBody         = L::translate("menu.map.body", map.name, map.description);
    }
    form.tab("map", L::translate("menu.tab.map"), mapBody + adminHint);
    for (auto const& [id, map] : MapRegister::availableMaps()) {
        form.button(
            "map",
            {cat(FC::White, map.name, "\n", currentLine(id == mapId, "#" + std::to_string(id))),
             ICON_MAP,
             Action::select_map,
             std::to_string(id)}
        );
    }

    // ---- mode ----
    form.tab("mode", L::translate("menu.tab.mode"), L::translate("menu.mode.body", modeName(mode)) + adminHint);
    for (auto m : kAllGameModes) {
        form.button(
            "mode",
            {cat(FC::White, modeName(m), "\n", currentLine(m == mode)),
             m == GameModeEnum::BombPlant ? ICON_BOMBPLANT : ICON_DEATHMATCH,
             Action::select_mode,
             std::string(toString(m))}
        );
    }

    // ---- admin (only shown to operators) ----
    if (admin) {
        form.tab("admin", L::translate("menu.tab.admin"), L::translate("menu.admin.body"));
        form.button(
            "admin",
            {cat(FC::LightPurple, L::translate("menu.admin.force_start"), "\n", FC::Gray, L::translate("menu.admin.force_start.sub")),
             ICON_FORCE_START,
             Action::force_start,
             std::nullopt}
        );
        for (auto* p : MemberManager::getPlayers()) {
            auto team = shownTeam(*p);
            form.button(
                "admin",
                {cat(FC::White, nameOf(*p), "\n", team ? coloredTeam(*team) : cat(FC::Gray, L::translate("team.auto"))),
                 team ? teamIcon(*team) : ICON_AUTO,
                 Action::edit_player,
                 nameOf(*p)}
            );
        }

        // ---- bots ----
        auto bots = BotManager::list();
        form.tab("bot", L::translate("menu.tab.bot"), L::translate("menu.bot.body", bots.size()));
        for (auto team : {TeamEnum::Attacker, TeamEnum::Defender}) {
            form.button(
                "bot",
                {cat(FC::White, L::translate("menu.bot.add"), "\n", teamColor(team), teamName(team)),
                 teamIcon(team),
                 Action::add_bot,
                 std::string(toString(team))}
            );
        }
        if (!bots.empty()) {
            form.button("bot", {cat(FC::Red, L::translate("menu.bot.clear"), "\n", FC::Gray, std::to_string(bots.size())), ICON_CLEAR, Action::clear_bots, std::nullopt});
        }
        for (auto const& name : bots) {
            std::string sub = cat(FC::Gray, "?");
            if (auto* b = findPlayerByName(name)) {
                if (auto team = teamOf(*b)) sub = cat(teamColor(*team), teamName(*team));
            }
            form.button("bot", {cat(FC::White, name, "\n", sub), ICON_BOT, Action::remove_bot, name});
        }

        // ---- debug weapons ----
        if (PhaseManager::inLobby()) {
            form.tab("debug", L::translate("menu.tab.debug"), L::translate("menu.debug.body"));
            auto weaponButton = [&](ShopProduct const& product, char const* subtitle) {
                form.button(
                    "debug",
                    {cat(FC::White, product.name, "\n", FC::Gray, L::translate(subtitle)),
                     product.iconPath,
                     Action::give_weapon,
                     product.productId}
                );
            };
            for (auto const& product : shopCatalog())
                if (product.category != ShopCategoryId::Armor) weaponButton(product, "menu.debug.give");
            for (auto const& gun : DebugWeaponCommand::previewGuns()) weaponButton(gun, "menu.debug.preview");
            form.button(
                "debug",
                {cat(FC::Red, L::translate("menu.debug.clear"), "\n", FC::Gray, L::translate("menu.debug.clear.sub")),
                 ICON_CLEAR,
                 Action::clear_weapons,
                 std::nullopt}
            );
        }
    }

    form.show(player, tabId, [](Player& p, TabbedActionFormResult<Action> const& r) {
        if (r.canceled || !r.action) return;
        std::string value = r.value.value_or("");
        PlayerId    id    = idOf(p);

        switch (*r.action) {
        case Action::select_team:
            run(p, CommandPermissionLevel::Any, [&]() { return RoomCommand::selectTeam(&p, value); });
            reopen(id, r.tabId);
            break;
        case Action::select_map:
            run(p, CommandPermissionLevel::GameDirectors, [&]() { return RoomCommand::settingMap(std::atoi(value.c_str())); });
            reopen(id, r.tabId);
            break;
        case Action::select_mode:
            run(p, CommandPermissionLevel::GameDirectors, [&]() { return RoomCommand::settingGamemode(value); });
            reopen(id, r.tabId);
            break;
        case Action::force_start:
            // The round starts: close the menu.
            run(p, CommandPermissionLevel::GameDirectors, [&]() { return RoomCommand::forcestart(); });
            break;
        case Action::edit_player: openPlayerTeamPage(p, value); break;
        case Action::add_bot: {
            auto team = parseTeam(value).value_or(TeamEnum::Attacker);
            run(p, CommandPermissionLevel::GameDirectors, [&]() {
                return std::optional{BotCommand::addBots(team, 1, location(p))};
            }, true);
            reopen(id, r.tabId);
            break;
        }
        case Action::clear_bots:
            run(p, CommandPermissionLevel::GameDirectors, [&]() { return std::optional{BotCommand::clearBots()}; }, true);
            reopen(id, r.tabId);
            break;
        case Action::remove_bot:
            run(p, CommandPermissionLevel::GameDirectors, [&]() { return std::optional{BotCommand::removeBot(value)}; }, true);
            reopen(id, r.tabId);
            break;
        // The menu stays closed: the weapon is what the player wants to look at now.
        case Action::give_weapon:
            run(p, CommandPermissionLevel::GameDirectors, [&]() { return std::optional{DebugWeaponCommand::give({&p}, value)}; }, true);
            break;
        case Action::clear_weapons:
            run(p, CommandPermissionLevel::GameDirectors, [&]() { return std::optional{DebugWeaponCommand::clear({&p})}; }, true);
            break;
        }
    });
}

} // namespace xbf::game::LobbyMenu
