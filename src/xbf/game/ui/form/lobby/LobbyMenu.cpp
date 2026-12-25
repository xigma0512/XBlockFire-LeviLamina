#include "xbf/game/ui/form/lobby/LobbyMenu.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/game/command/handlers/Bots.h"
#include "xbf/game/command/handlers/DebugWeapons.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/form/common/CardText.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace xbf::game::LobbyMenu {

// Everything is a card (CardText.h) in one of the two lobby layouts of the resource pack. After an action the page
// opens again with the new state, so nobody drops out of the menu.

namespace {

// ---- must match tools/rp/gen_shop_form.py ----
constexpr char const* TITLE_MARKER_TEAM     = "§s§h§o§p§2§r"; // players: the teams next to a text
constexpr char const* TITLE_MARKER_MENU     = "§s§h§o§p§1§r"; // admins: four columns
constexpr char const* TITLE_MARKER_HEADINGS = "§3§r";         // after MENU: with the column headings
constexpr char        COLUMNS[]             = {'E', 'M', 'G', 'K'};
constexpr char        TEAM_COLUMN = 'E', MAP_COLUMN = 'M', MODE_COLUMN = 'G', ADMIN_COLUMN = 'K';
constexpr std::size_t CARD_ROWS   = 5; // the first page is not split up: at most five maps
constexpr std::size_t PAGE_CARDS  = std::size(COLUMNS) * CARD_ROWS;

// ---- icons (vanilla textures + the pack's own item textures) ----
constexpr char const* ICON_SPECTATOR   = "textures/items/ender_eye";
constexpr char const* ICON_ATTACKER    = "textures/items/c4";
constexpr char const* ICON_AUTO        = "textures/items/compass_item";
constexpr char const* ICON_DEFENDER    = "textures/items/defuser";
constexpr char const* ICON_MAP         = "textures/items/map_filled";
constexpr char const* ICON_BOMBPLANT   = "textures/items/c4";
constexpr char const* ICON_DEATHMATCH  = "textures/items/gun/ak47";
constexpr char const* ICON_FORCE_START = "textures/items/clock_item";
constexpr char const* ICON_PLAYERS     = "textures/items/name_tag";
constexpr char const* ICON_BOT         = "textures/items/armor_stand";
constexpr char const* ICON_CLEAR       = "textures/blocks/barrier";
constexpr char const* ICON_BACK        = "textures/items/arrow";

constexpr std::array<TeamEnum, 3> kAllTeams = {TeamEnum::Attacker, TeamEnum::Defender, TeamEnum::Spectator};

struct Card {
    std::string                  name;
    std::string                  detail; // second line
    std::string                  icon;
    std::function<void(Player&)> onClick;
    bool                         current     = false;
    char const*                  nameColor   = FC::White;
    char const*                  detailColor = FC::Gray;
    char                         column      = TEAM_COLUMN; // lists set it themselves
};

void show(Player& player, std::string const& title, std::string const& body, std::vector<Card> cards) {
    ll::form::SimpleForm form{title, body};
    for (auto const& card : cards) {
        auto state = card.current ? CardState::Owned : CardState::Available;
        form.appendButton(
            cardText(card.column, state, card.name, card.detail, card.nameColor, card.detailColor), card.icon, "path"
        );
    }
    form.sendTo(player, [cards = std::move(cards)](Player& p, int selection, ll::form::FormCancelReason) {
        if (selection >= 0 && (std::size_t)selection < cards.size()) cards[(std::size_t)selection].onClick(p);
    });
}

// A page behind the admins' first one, filled row by row: `fixed` cards on every page, then the items.
struct List {
    std::string       title;
    std::string       body;
    std::vector<Card> fixed;
    std::vector<Card> items;
};

void showList(Player& player, std::shared_ptr<List const> list, std::size_t from = 0) {
    auto        cards = list->fixed;
    std::size_t room  = PAGE_CARDS - cards.size();
    if (list->items.size() > room) {
        --room;
        std::size_t next = from + room < list->items.size() ? from + room : 0;
        cards.push_back({L::translate("menu.next"), "", ICON_BACK, [list, next](Player& p) { showList(p, list, next); }});
    }
    for (std::size_t i = from; i < list->items.size() && i < from + room; ++i) cards.push_back(list->items[i]);
    for (std::size_t i = 0; i < cards.size(); ++i) cards[i].column = COLUMNS[i % std::size(COLUMNS)];
    show(player, TITLE_MARKER_MENU + list->title, list->body, std::move(cards));
}

// ---- state ----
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

std::string mapAuthor(GameMapType const& map) {
    return map.author.empty() ? std::string() : L::translate("menu.map.author", map.author);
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

struct TeamCounts {
    std::size_t attackers, defenders, spectators, undecided;

    [[nodiscard]] std::size_t of(TeamEnum team) const {
        return team == TeamEnum::Attacker ? attackers : team == TeamEnum::Defender ? defenders : spectators;
    }
};

TeamCounts countTeams() {
    TeamCounts counts{};
    for (auto* p : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*p);
        if (team == TeamEnum::Attacker) ++counts.attackers;
        else if (team == TeamEnum::Defender) ++counts.defenders;
        // in the lobby those who did not choose are listed as spectators
        else if (PhaseManager::inLobby() && !MemberManager::chosenTeam(*p)) ++counts.undecided;
        else ++counts.spectators;
    }
    return counts;
}

// Runs a room / bot handler after the permission check its command registration enforces. Failures are always
// shown; success messages only when `showSuccess` (room handlers already announce themselves in chat).
void run(
    Player&                                              player,
    CommandPermissionLevel                               required,
    std::function<std::optional<CommandResult>()> const& fn,
    bool                                                 showSuccess = false
) {
    if (player.getCommandPermissionLevel() < required) {
        sendMessage(player, cat(FC::Red, L::translate("menu.no_permission")));
        return;
    }
    auto result = fn();
    if (!result) return;
    if (!result->success) sendMessage(player, cat(FC::Red, result->message));
    else if (showSuccess && !result->message.empty()) sendMessage(player, result->message);
}

// A click that runs an admin action, then opens a page again (`then` may be empty: the menu stays closed).
template <class Action>
std::function<void(Player&)> adminClick(Action action, std::function<void(Player&)> then, bool showSuccess = false) {
    return [=](Player& p) {
        run(p, CommandPermissionLevel::GameDirectors, [&]() -> std::optional<CommandResult> { return action(p); }, showSuccess);
        if (then) then(p);
    };
}

// The three teams and "auto". `choose` gets the name that RoomCommand's team handlers take.
std::vector<Card> teamCards(
    std::optional<TeamEnum>                          current,
    std::optional<TeamCounts>                        counts,
    std::function<void(Player&, std::string const&)> choose
) {
    std::vector<Card> cards;
    for (auto team : kAllTeams) {
        cards.push_back(
            {teamName(team),
             counts ? L::translate("menu.team.members", counts->of(team)) : std::string(),
             teamIcon(team),
             [choose, name = std::string(toString(team))](Player& p) { choose(p, name); },
             current == team,
             teamColor(team)}
        );
    }
    cards.push_back(
        {L::translate("team.auto"),
         L::translate("menu.team.auto.sub"),
         ICON_AUTO,
         [choose](Player& p) { choose(p, RoomCommand::AUTO_TEAM); },
         !current}
    );
    return cards;
}

Card backCard(std::function<void(Player&)> to) { return {L::translate("menu.back"), "", ICON_BACK, std::move(to)}; }

// ---- the pages behind the admins' first one ----
void openPlayers(Player& viewer);

void openPlayerTeam(Player& viewer, std::string const& targetName) {
    auto* target = findPlayerByName(targetName);
    if (!target) {
        sendMessage(viewer, cat(FC::Red, L::translate("menu.player.gone", targetName)));
        openPlayers(viewer);
        return;
    }

    auto choose = [targetName](Player& p, std::string const& team) {
        run(p, CommandPermissionLevel::GameDirectors, [&]() -> std::optional<CommandResult> {
            auto* t = findPlayerByName(targetName);
            if (!t) return CommandResult::fail(L::translate("menu.player.gone", targetName));
            return RoomCommand::adminSelectTeam({t}, team);
        }, true);
        openPlayers(p);
    };
    auto list = std::make_shared<List>(
        L::translate("menu.players"),
        L::translate("menu.player.body", targetName),
        std::vector{backCard(openPlayers)},
        teamCards(shownTeam(*target), std::nullopt, choose)
    );
    showList(viewer, list);
}

void openPlayers(Player& viewer) {
    auto players = MemberManager::getPlayers();
    std::ranges::sort(players, {}, [](Player* p) { return nameOf(*p); }); // else every visit has another order

    std::vector<Card> items;
    for (auto* p : players) {
        auto team = shownTeam(*p);
        items.push_back(
            {.name        = nameOf(*p),
             .detail      = team ? teamName(*team) : L::translate("team.auto"),
             .icon        = team ? teamIcon(*team) : ICON_AUTO,
             .onClick     = [name = nameOf(*p)](Player& v) { openPlayerTeam(v, name); },
             .detailColor = team ? teamColor(*team) : FC::Gray}
        );
    }
    showList(
        viewer,
        std::make_shared<List>(
            L::translate("menu.players"), L::translate("menu.players.body"), std::vector{backCard(open)}, std::move(items)
        )
    );
}

void openBots(Player& viewer) {
    auto bots  = BotManager::list();
    auto fixed = std::vector{backCard(open)};
    for (auto team : {TeamEnum::Attacker, TeamEnum::Defender}) {
        fixed.push_back(
            {.name        = L::translate("menu.bots.add"),
             .detail      = teamName(team),
             .icon        = teamIcon(team),
             .onClick     = adminClick([team](Player& p) { return BotCommand::addBots(team, 1, location(p)); }, openBots, true),
             .detailColor = teamColor(team)}
        );
    }
    bool active = BotBrain::isActive();
    fixed.push_back(
        {.name        = L::translate("menu.bots.active"),
         .detail      = L::translate(active ? "menu.bots.active.on" : "menu.bots.active.off"),
         .icon        = ICON_BOT,
         .onClick     = adminClick([active](Player&) { return BotCommand::setBotsActive(!active); }, openBots, true),
         .detailColor = active ? FC::Green : FC::Gray}
    );
    if (!bots.empty()) {
        fixed.push_back(
            {L::translate("menu.bots.clear"),
             L::translate("menu.bots.count", bots.size()),
             ICON_CLEAR,
             adminClick([](Player&) { return BotCommand::clearBots(); }, openBots, true),
             false,
             FC::Red}
        );
    }

    std::vector<Card> items;
    for (auto const& name : bots) {
        auto* bot  = findPlayerByName(name);
        auto  team = bot ? teamOf(*bot) : std::nullopt;
        items.push_back(
            {.name        = name,
             .detail      = team ? teamName(*team) : std::string("?"),
             .icon        = ICON_BOT,
             .onClick     = adminClick([name](Player&) { return BotCommand::removeBot(name); }, openBots, true),
             .detailColor = team ? teamColor(*team) : FC::Gray}
        );
    }
    showList(
        viewer,
        std::make_shared<List>(L::translate("menu.bots"), L::translate("menu.bots.body"), std::move(fixed), std::move(items))
    );
}

// The menu stays closed after a choice: the weapon is what the player wants to look at now.
void openWeapons(Player& viewer) {
    auto fixed = std::vector{backCard(open)};
    fixed.push_back(
        {L::translate("menu.weapons.clear"),
         "",
         ICON_CLEAR,
         adminClick([](Player& p) { return DebugWeaponCommand::clear({&p}); }, nullptr, true),
         false,
         FC::Red}
    );

    std::vector<Card> items;
    for (auto const& product : shopCatalog()) {
        if (product.category == ShopCategoryId::Armor) continue;
        bool gun = product.category != ShopCategoryId::Throwable;
        items.push_back(
            {product.name,
             L::translate(gun ? roleKey(product.role) : "menu.weapons.give"),
             product.iconPath,
             adminClick([id = product.productId](Player& p) { return DebugWeaponCommand::give({&p}, id); }, nullptr, true)}
        );
    }
    showList(
        viewer,
        std::make_shared<List>(
            L::translate("menu.weapons"), L::translate("menu.weapons.body"), std::move(fixed), std::move(items)
        )
    );
}

// ---- first pages ----
std::vector<Card> ownTeamCards(Player& player, TeamCounts const& counts) {
    return teamCards(shownTeam(player), counts, [](Player& p, std::string const& team) {
        run(p, CommandPermissionLevel::Any, [&] { return RoomCommand::selectTeam(&p, team); });
        // To show the new choice; not over the picture of a match that runs or is about to begin.
        if (PhaseManager::inLobby() && !PhaseManager::isPhaseTransitioning()) open(p);
    });
}

void openForPlayer(Player& player) {
    auto        counts = countTeams();
    std::string map;
    if (int id = gameroom().gameMapId(); MapRegister::hasMap(id)) {
        auto const& type = MapRegister::getMap(id);
        map              = type.name;
        if (!type.author.empty()) map += cat("\n", FC::Gray, mapAuthor(type));
    }
    // six lines at most: the panel has no room for more (gen_shop_form.py team_panel). The cards show the other counts.
    auto info = L::translate("menu.info", map, modeName(gameroom().gameMode()), counts.undecided);
    show(player, TITLE_MARKER_TEAM + L::translate("menu.title"), info, ownTeamCards(player, counts));
}

void openForAdmin(Player& player) {
    auto counts = countTeams();
    auto cards  = ownTeamCards(player, counts);

    for (auto const& [id, map] : MapRegister::availableMaps()) {
        cards.push_back(
            {.name    = map.name,
             .detail  = mapAuthor(map),
             .icon    = ICON_MAP,
             .onClick = adminClick([id](Player&) { return RoomCommand::settingMap(id); }, open),
             .current = id == gameroom().gameMapId(),
             .column  = MAP_COLUMN}
        );
    }
    for (auto mode : kAllGameModes) {
        cards.push_back(
            {.name    = modeName(mode),
             .icon    = mode == GameModeEnum::BombPlant ? ICON_BOMBPLANT : ICON_DEATHMATCH,
             .onClick = adminClick([mode](Player&) { return RoomCommand::settingGamemode(toString(mode)); }, open),
             .current = mode == gameroom().gameMode(),
             .column  = MODE_COLUMN}
        );
    }

    cards.push_back(
        {.name      = L::translate("menu.force_start"),
         .detail    = L::translate("menu.force_start.sub"),
         .icon      = ICON_FORCE_START,
         .onClick   = adminClick([](Player&) { return RoomCommand::forcestart(); }, nullptr),
         .nameColor = FC::LightPurple,
         .column    = ADMIN_COLUMN}
    );
    cards.push_back(
        {.name    = L::translate("menu.players"),
         .detail  = L::translate("menu.team.members", MemberManager::getPlayers().size()),
         .icon    = ICON_PLAYERS,
         .onClick = openPlayers,
         .column  = ADMIN_COLUMN}
    );
    cards.push_back(
        {.name    = L::translate("menu.bots"),
         .detail  = L::translate("menu.bots.count", BotManager::list().size()),
         .icon    = ICON_BOT,
         .onClick = openBots,
         .column  = ADMIN_COLUMN}
    );
    if (PhaseManager::inLobby()) {
        cards.push_back(
            {.name    = L::translate("menu.weapons"),
             .detail  = L::translate("menu.weapons.sub"),
             .icon    = ICON_DEATHMATCH,
             .onClick = openWeapons,
             .column  = ADMIN_COLUMN}
        );
    }

    show(
        player,
        cat(TITLE_MARKER_MENU, TITLE_MARKER_HEADINGS, L::translate("menu.title")),
        L::translate("menu.teams", counts.attackers, counts.defenders, counts.spectators, counts.undecided),
        std::move(cards)
    );
}

} // namespace

void open(Player& player) {
    if (isAdmin(player)) openForAdmin(player);
    else openForPlayer(player);
}

} // namespace xbf::game::LobbyMenu
