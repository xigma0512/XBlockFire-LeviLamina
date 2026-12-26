#include "xbf/game/ui/form/admin/AdminMenu.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/game/command/handlers/Bots.h"
#include "xbf/game/command/handlers/DebugWeapons.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/AdminSettings.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/form/admin/SettingsForm.h"
#include "xbf/game/ui/form/lobby/MenuPages.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <format>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace xbf::game::AdminMenu {

using namespace MenuPages;
using MatchSettings::BombPlantRules;
using MatchSettings::Config;
using MatchSettings::DeathmatchRules;
using SettingsForm::Field;

namespace {

constexpr char const* ICON_RULES = "textures/items/book_writable";
constexpr char const* ICON_SCORE = "textures/items/gold_ingot";
constexpr char const* ICON_SHOP  = "textures/items/emerald";

using Click = std::function<void(Player&)>;

bool mayUse(Player& player) {
    if (isOperator(player)) return true;
    sendMessage(player, cat(FC::Red, L::translate("menu.no_permission")));
    return false;
}

// Every page of this menu is shown by one of these two.
void page(Player& player, List list) {
    if (mayUse(player)) MenuPages::show(player, std::move(list));
}
void columnsPage(Player& player, std::string const& title, std::string const& body, std::vector<Card> const& cards) {
    if (mayUse(player)) MenuPages::show(player, Layout::Columns, title, body, cards);
}

// Runs a handler of the commands, then opens a page again (`then` may be empty: the menu stays closed). Failures are
// always told; successes only with `showSuccess`: the handlers for the room announce them in the chat themselves.
template <class Action>
Click action(Action run, Click then, bool showSuccess = false) {
    return [=](Player& p) {
        if (!mayUse(p)) return;
        CommandResult result = run(p);
        if (!result.success) sendMessage(p, cat(FC::Red, result.message));
        else if (showSuccess && !result.message.empty()) sendMessage(p, result.message);
        if (then) then(p);
    };
}

Card backCard(Click to) { return {L::translate("menu.back"), "", ICON_BACK, std::move(to)}; }

std::string label(char const* field) { return L::translate(cat("setting.", field)); }
std::string minutes(int seconds) { return std::format("{}:{:02}", seconds / 60, seconds % 60); }
bool        inMatch() { return !PhaseManager::inLobby(); }

// ---- match ----
void openMatch(Player& player) {
    List list{.title = L::translate("admin.match"), .fixed = {backCard(open)}};
    list.body = !inMatch() ? L::translate("admin.match.lobby")
                           : L::translate("admin.match.score", variableNumber("attacker_score", 0), variableNumber("defender_score", 0));
    list.items.push_back(
        {.name      = L::translate(inMatch() ? "admin.match.restart" : "menu.force_start"),
         .detail    = L::translate(inMatch() ? "admin.match.restart.sub" : "menu.force_start.sub"),
         .icon      = ICON_CLOCK,
         .onClick   = action([](Player&) { return RoomCommand::forcestart(); }, nullptr),
         .nameColor = FC::LightPurple}
    );
    if (inMatch()) {
        list.items.push_back(
            {.name      = L::translate("command.force_stop"),
             .detail    = L::translate("admin.match.stop.sub"),
             .icon      = ICON_CLEAR,
             .onClick   = action([](Player&) { return RoomCommand::forcestop(); }, nullptr),
             .nameColor = FC::Red}
        );
    }
    page(player, std::move(list));
}

// ---- mode, map and map rotation ----
void openMaps(Player& player, std::string const& result) {
    auto reopen = [](Player& p) { openMaps(p, ""); };
    auto change = [](std::function<void(Config&)> edit) {
        return [edit = std::move(edit)](Player& p) {
            auto changed = AdminSettings::change(p, edit);
            for (auto const& note : changed.notes) sendMessage(p, cat(FC::Yellow, note));
            openMaps(p, cat(changed.ok ? FC::Green : FC::Red, L::translate(changed.ok ? "admin.rotation.saved" : "menu.no_permission")));
        };
    };

    std::vector<Card> cards;
    auto const&       rotation = MatchSettings::get().mapRotation;
    for (auto const& [id, map] : MapRegister::availableMaps()) {
        cards.push_back(
            {.name        = map.name,
             .detail      = inMatch() ? L::translate("admin.not_in_match") : map.author.empty() ? "" : L::translate("menu.map.author", map.author),
             .icon        = ICON_MAP,
             .onClick     = action([id](Player&) { return RoomCommand::settingMap(id); }, reopen),
             .current     = id == gameroom().gameMapId(),
             .column      = COLUMN_1,
             .unavailable = inMatch()}
        );
        auto place = std::ranges::find(rotation, id);
        cards.push_back(
            {.name        = map.name,
             .detail      = place == rotation.end() ? L::translate("admin.rotation.out") : L::translate("admin.rotation.place", place - rotation.begin() + 1),
             .icon        = ICON_MAP,
             .onClick     = change([id](Config& config) { AdminSettings::toggleMap(config, id); }),
             .current     = place != rotation.end(),
             .column      = COLUMN_3}
        );
    }
    for (auto mode : kAllGameModes) {
        cards.push_back(
            {.name        = L::translate(cat("mode.", toString(mode))),
             .detail      = inMatch() ? L::translate("admin.not_in_match") : "",
             .icon        = mode == GameModeEnum::BombPlant ? ICON_BOMBPLANT : ICON_DEATHMATCH,
             .onClick     = action([mode](Player&) { return RoomCommand::settingGamemode(toString(mode)); }, reopen),
             .current     = mode == gameroom().gameMode(),
             .column      = COLUMN_2,
             .unavailable = inMatch()}
        );
    }
    auto back   = backCard(open);
    back.column = COLUMN_4;
    cards.push_back(back);
    cards.push_back(
        {.name    = L::translate("admin.defaults"),
         .detail  = L::translate("admin.rotation"),
         .icon    = ICON_CLEAR,
         .onClick = change([](Config& config) { config.mapRotation = Config{}.mapRotation; }),
         .column  = COLUMN_4}
    );
    columnsPage(player, L::translate("admin.maps"), result.empty() ? L::translate("admin.maps.body") : result, cards);
}

// ---- rules ----
void openBombPlant(Player& player, std::string const& result);

void openBombPlantScore(Player& player) {
    SettingsForm::open(
        player,
        {.title  = L::translate("admin.bomb.score"),
         .note   = L::translate("admin.bomb.score.note"),
         .fields = {
             {.label = label("bombPlant.winningScore"), .number = [](Config& c) -> int& { return c.bombPlant.winningScore; }, .range = BombPlantRules::WINNING_SCORE},
             {.label = label("bombPlant.switchSidesAfter"), .number = [](Config& c) -> int& { return c.bombPlant.switchSidesAfter; }, .range = {1, BombPlantRules::WINNING_SCORE.max - 1}},
             {.label = label("bombPlant.overtime"), .flag = [](Config& c) -> bool& { return c.bombPlant.overtime; }},
             {.label = label("bombPlant.overtimeLead"), .number = [](Config& c) -> int& { return c.bombPlant.overtimeLead; }, .range = BombPlantRules::OVERTIME_LEAD},
             {.label = label("bombPlant.overtimeMaxScore"), .number = [](Config& c) -> int& { return c.bombPlant.overtimeMaxScore; }, .range = {1, BombPlantRules::MAX_OVERTIME_SCORE}},
         },
         .reset = [](Config& config, Config const& defaults) {
             auto&       rules        = config.bombPlant;
             auto const& from         = defaults.bombPlant;
             rules.winningScore       = from.winningScore;
             rules.switchSidesAfter   = from.switchSidesAfter;
             rules.overtime           = from.overtime;
             rules.overtimeLead       = from.overtimeLead;
             rules.overtimeMaxScore   = from.overtimeMaxScore;
         },
         .back = openBombPlant}
    );
}

void openBombPlantTimes(Player& player) {
    SettingsForm::open(
        player,
        {.title  = L::translate("admin.bomb.times"),
         .fields = {
             {.label = label("bombPlant.firstBuyingSeconds"), .number = [](Config& c) -> int& { return c.bombPlant.firstBuyingSeconds; }, .range = BombPlantRules::BUYING, .step = 5},
             {.label = label("bombPlant.buyingSeconds"), .number = [](Config& c) -> int& { return c.bombPlant.buyingSeconds; }, .range = BombPlantRules::BUYING, .step = 5},
             {.label = label("bombPlant.roundSeconds"), .number = [](Config& c) -> int& { return c.bombPlant.roundSeconds; }, .range = BombPlantRules::ROUND, .step = 10},
             {.label = label("bombPlant.c4Seconds"), .number = [](Config& c) -> int& { return c.bombPlant.c4Seconds; }, .range = BombPlantRules::C4, .step = 5},
         },
         .reset = [](Config& config, Config const& defaults) {
             auto&       rules        = config.bombPlant;
             auto const& from         = defaults.bombPlant;
             rules.firstBuyingSeconds = from.firstBuyingSeconds;
             rules.buyingSeconds      = from.buyingSeconds;
             rules.roundSeconds       = from.roundSeconds;
             rules.c4Seconds          = from.c4Seconds;
         },
         .back = openBombPlant}
    );
}

void openBombPlantPoints(Player& player) {
    std::size_t        rounds = std::max(MatchSettings::get().bombPlant.pointLimits.size(), Config{}.bombPlant.pointLimits.size());
    std::vector<Field> fields;
    for (std::size_t i = 0; i < rounds; ++i) {
        fields.push_back(
            {.label  = L::translate(i + 1 < rounds ? "admin.bomb.points.round" : "admin.bomb.points.last", i + 1),
             .number = [i, rounds](Config& c) -> int& { return AdminSettings::pointLimit(c, i, rounds); },
             .range  = BombPlantRules::POINTS}
        );
    }
    SettingsForm::open(
        player,
        {.title  = L::translate("admin.bomb.points"),
         .note   = L::translate("admin.bomb.points.note"),
         .fields = std::move(fields),
         .reset  = [](Config& config, Config const& defaults) { config.bombPlant.pointLimits = defaults.bombPlant.pointLimits; },
         .back   = openBombPlant}
    );
}

void openBombPlant(Player& player, std::string const& result) {
    auto const& rules = MatchSettings::get().bombPlant;
    std::string points;
    for (std::size_t i = 0; i < std::min<std::size_t>(rules.pointLimits.size(), 4); ++i) points += (i ? "/" : "") + std::to_string(rules.pointLimits[i]);
    page(
        player,
        {.title = L::translate("admin.bomb"),
         .body  = result,
         .fixed = {
             backCard(open),
             {L::translate("admin.bomb.score"), L::translate("admin.bomb.sub", rules.winningScore), ICON_SCORE, openBombPlantScore},
             {L::translate("admin.bomb.times"), L::translate("admin.bomb.times.sub", minutes(rules.roundSeconds)), ICON_CLOCK, openBombPlantTimes},
             {L::translate("admin.bomb.points"), points, ICON_SHOP, openBombPlantPoints},
         }}
    );
}

void openHome(Player& player, std::string const& result);

void openDeathmatch(Player& player) {
    SettingsForm::open(
        player,
        {.title  = L::translate("admin.deathmatch"),
         .note   = L::translate("admin.deathmatch.note"),
         .fields = {
             {.label = label("deathmatch.winningScore"), .number = [](Config& c) -> int& { return c.deathmatch.winningScore; }, .range = DeathmatchRules::WINNING_SCORE},
             {.label = label("deathmatch.matchMinutes"), .number = [](Config& c) -> int& { return c.deathmatch.matchSeconds; }, .range = DeathmatchRules::MATCH, .unit = 60},
             {.label = label("deathmatch.respawnSeconds"), .number = [](Config& c) -> int& { return c.deathmatch.respawnSeconds; }, .range = DeathmatchRules::RESPAWN},
             {.label = label("deathmatch.healthPacks"), .flag = [](Config& c) -> bool& { return c.deathmatch.healthPacks; }},
             {.label = label("deathmatch.healthPackSeconds"), .number = [](Config& c) -> int& { return c.deathmatch.healthPackSeconds; }, .range = DeathmatchRules::HEALTH_PACK, .step = 5},
         },
         .reset = [](Config& config, Config const& defaults) { config.deathmatch = defaults.deathmatch; },
         .back  = openHome}
    );
}

void openAutoStart(Player& player) {
    SettingsForm::open(
        player,
        {.title  = L::translate("admin.auto_start"),
         .note   = L::translate("admin.auto_start.note"),
         .fields = {
             {.label = label("autoStart"), .flag = [](Config& c) -> bool& { return c.autoStart; }},
             {.label = label("autoStartPlayers"), .number = [](Config& c) -> int& { return c.autoStartPlayers; }, .range = Config::AUTO_START_PLAYERS},
             {.label = label("autoStartSeconds"), .number = [](Config& c) -> int& { return c.autoStartSeconds; }, .range = Config::AUTO_START_SECONDS, .step = 5},
         },
         .reset = [](Config& config, Config const& defaults) {
             config.autoStart        = defaults.autoStart;
             config.autoStartPlayers = defaults.autoStartPlayers;
             config.autoStartSeconds = defaults.autoStartSeconds;
         },
         .back = openHome}
    );
}

// ---- players ----
void openPlayers(Player& viewer);

void openPlayerTeam(Player& viewer, std::string const& targetName) {
    auto* target = findPlayerByName(targetName);
    if (!target) {
        sendMessage(viewer, cat(FC::Red, L::translate("menu.player.gone", targetName)));
        openPlayers(viewer);
        return;
    }
    auto choose = [targetName](Player& p, std::string const& team) {
        action([&](Player&) {
            auto* t = findPlayerByName(targetName);
            if (!t) return CommandResult::fail(L::translate("menu.player.gone", targetName));
            return RoomCommand::adminSelectTeam({t}, team);
        }, openPlayers, true)(p);
    };
    page(
        viewer,
        {.title = L::translate("admin.players"),
         .body  = L::translate("menu.player.body", targetName),
         .fixed = {backCard(openPlayers)},
         .items = teamCards(shownTeam(*target), std::nullopt, choose)}
    );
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
    page(viewer, {L::translate("admin.players"), L::translate("menu.players.body"), {backCard(open)}, std::move(items)});
}

// ---- bots ----
void openBots(Player& viewer) {
    auto bots  = BotManager::list();
    auto fixed = std::vector{backCard(open)};
    for (auto team : {TeamEnum::Attacker, TeamEnum::Defender}) {
        fixed.push_back(
            {.name        = L::translate("menu.bots.add"),
             .detail      = teamName(team),
             .icon        = teamIcon(team),
             .onClick     = action([team](Player& p) { return BotCommand::addBots(team, 1, location(p)); }, openBots, true),
             .detailColor = teamColor(team)}
        );
    }
    bool active = BotBrain::isActive();
    fixed.push_back(
        {.name        = L::translate("menu.bots.active"),
         .detail      = L::translate(active ? "menu.bots.active.on" : "menu.bots.active.off"),
         .icon        = ICON_BOT,
         .onClick     = action([active](Player&) { return BotCommand::setBotsActive(!active); }, openBots, true),
         .detailColor = active ? FC::Green : FC::Gray}
    );
    if (!bots.empty()) {
        fixed.push_back(
            {.name      = L::translate("menu.bots.clear"),
             .detail    = L::translate("menu.bots.count", bots.size()),
             .icon      = ICON_CLEAR,
             .onClick   = action([](Player&) { return BotCommand::clearBots(); }, openBots, true),
             .nameColor = FC::Red}
        );
    }

    std::vector<Card> items;
    for (auto const& name : bots) {
        auto* bot  = findPlayerByName(name);
        auto  team = bot && MemberManager::includePlayer(*bot) ? std::optional{MemberManager::getPlayerTeam(*bot)} : std::nullopt;
        items.push_back(
            {.name        = name,
             .detail      = team ? teamName(*team) : std::string("?"),
             .icon        = ICON_BOT,
             .onClick     = action([name](Player&) { return BotCommand::removeBot(name); }, openBots, true),
             .detailColor = team ? teamColor(*team) : FC::Gray}
        );
    }
    page(viewer, {L::translate("menu.bots"), L::translate("menu.bots.body"), std::move(fixed), std::move(items)});
}

// ---- test weapons ----
// The menu stays closed after a choice: the weapon is what the player wants to look at now.
void openWeapons(Player& viewer) {
    auto fixed = std::vector{backCard(open)};
    fixed.push_back(
        {.name      = L::translate("menu.weapons.clear"),
         .icon      = ICON_CLEAR,
         .onClick   = action([](Player& p) { return DebugWeaponCommand::clear({&p}); }, nullptr, true),
         .nameColor = FC::Red}
    );

    std::vector<Card> items;
    for (auto const& product : shopCatalog()) {
        if (product.category == ShopCategoryId::Armor) continue;
        bool gun = product.category != ShopCategoryId::Throwable;
        items.push_back(
            {product.name,
             L::translate(gun ? roleKey(product.role) : "menu.weapons.give"),
             product.iconPath,
             action([id = product.productId](Player& p) { return DebugWeaponCommand::give({&p}, id); }, nullptr, true)}
        );
    }
    page(viewer, {L::translate("menu.weapons"), L::translate("menu.weapons.body"), std::move(fixed), std::move(items)});
}

// ---- first page ----
void openHome(Player& player, std::string const& result) {
    auto        counts   = countTeams();
    auto const& settings = MatchSettings::get();
    auto        map      = MapRegister::hasMap(gameroom().gameMapId()) ? MapRegister::getMap(gameroom().gameMapId()).name : std::string();
    auto        body     = L::translate("menu.teams", counts.attackers, counts.defenders, counts.spectators, counts.undecided);

    List list{.title = L::translate("admin.title"), .body = result.empty() ? body : result};
    list.items = {
        {L::translate("admin.match"), L::translate(inMatch() ? "admin.match.running" : "admin.match.lobby"), ICON_CLOCK, openMatch},
        {L::translate("admin.maps"), map, ICON_MAP, [](Player& p) { openMaps(p, ""); }},
        {L::translate("admin.bomb"), L::translate("admin.bomb.sub", settings.bombPlant.winningScore), ICON_BOMBPLANT, [](Player& p) { openBombPlant(p, ""); }},
        {L::translate("admin.deathmatch"), L::translate("admin.deathmatch.sub", settings.deathmatch.winningScore), ICON_DEATHMATCH, openDeathmatch},
        {L::translate("admin.auto_start"),
         settings.autoStart ? L::translate("admin.auto_start.sub", settings.autoStartPlayers, settings.autoStartSeconds) : L::translate("admin.auto_start.off"),
         ICON_RULES,
         openAutoStart},
        {L::translate("admin.players"), L::translate("menu.team.members", MemberManager::getPlayers().size()), ICON_PLAYERS, openPlayers},
        {L::translate("menu.bots"), L::translate("menu.bots.count", BotManager::list().size()), ICON_BOT, openBots},
        {.name        = L::translate("menu.weapons"),
         .detail      = L::translate(inMatch() ? "admin.not_in_match" : "menu.weapons.sub"),
         .icon        = ICON_DEATHMATCH,
         .onClick     = openWeapons,
         .unavailable = inMatch()},
    };
    page(player, std::move(list));
}

} // namespace

void open(Player& player) { openHome(player, ""); }

} // namespace xbf::game::AdminMenu
