#include "xbf/game/ui/form/admin/AdminMenu.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/game/command/handlers/Bots.h"
#include "xbf/game/command/handlers/DebugWeapons.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/AdminSettings.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/form/admin/AdminPage.h"
#include "xbf/game/ui/form/admin/SettingsForm.h"
#include "xbf/game/ui/form/lobby/MenuPages.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"
#include "xbf/game/ui/form/rooms/RoomText.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace xbf::game::AdminMenu {

using AdminPage::Card;
using AdminPage::Page;
using AdminPage::Place;
using MatchSettings::BombPlantRules;
using MatchSettings::Config;
using MatchSettings::DeathmatchRules;

namespace {

using Click = std::function<void(Player&)>;

bool mayUse(Player& player) {
    if (isOperator(player)) return true;
    sendMessage(player, cat(FC::Red, L::translate("menu.no_permission")));
    return false;
}

bool        inMatch(Room& room) { return !room.phases().inLobby(); }
std::string label(char const* field) { return L::translate(cat("setting.", field)); }

// Runs a handler of the commands, then opens a page again (`then` may be empty: the menu stays closed). Failures are
// always told, successes only with `tellSuccess`: most handlers announce them in the chat, or the page shows it.
template <class Action>
Click action(Action run, Click then, bool tellSuccess = false) {
    return [=](Player& p) {
        if (!mayUse(p)) return;
        CommandResult result = run(p);
        if (!result.success) sendMessage(p, cat(FC::Red, result.message));
        else if (tellSuccess) sendMessage(p, result.message);
        if (then) then(p);
    };
}

void openRooms(Player& player);
void openMatch(Player& player, std::string const& result);
void openTeams(Player& player);
void openWeapons(Player& player);

enum class Tab { Rooms, Match, Teams, Weapons };

bool inSmallLobby(Player& player) { return Rooms::of(player).id() == kLobbyRoom; }

// Every page of this menu is shown by this one.
void show(Player& player, Tab tab, Page page) {
    if (!mayUse(player)) return;
    auto tabCard = [&](Tab of, char const* name, Click open) {
        auto state = of == tab ? CardState::Owned : CardState::Available;
        return Card{.place = Place::Tab, .name = L::translate(name), .onClick = std::move(open), .state = state};
    };
    std::vector<Card> tabs{
        tabCard(Tab::Rooms, "admin.rooms", openRooms),
        tabCard(Tab::Match, "admin.match", [](Player& p) { openMatch(p, ""); }),
        tabCard(Tab::Teams, "admin.teams", openTeams)
    };
    if (DebugWeaponCommand::allowed(player)) tabs.push_back(tabCard(Tab::Weapons, "admin.weapons", openWeapons));
    page.cards.insert(page.cards.begin(), tabs.begin(), tabs.end());
    // The other tabs are about the room the admin is in.
    if (tab != Tab::Rooms && page.result.empty()) {
        page.result = inSmallLobby(player) ? L::translate("admin.in_lobby")
                                           : L::translate("admin.editing", Rooms::of(player).id() + 1);
    }
    AdminPage::show(player, page);
}

// ---- rules ----
// Saves, and shows the first page with what became of it.
Click change(std::function<void(Config&)> edit) {
    return [edit = std::move(edit)](Player& p) {
        auto result = AdminSettings::change(p, edit);
        for (auto const& note : result.notes) sendMessage(p, cat(FC::Yellow, note));
        openMatch(p, cat(result.ok ? FC::Green : FC::Red, result.text));
    };
}

void openBombPlantRules(Player& player) {
    SettingsForm::Page page{.title = L::translate("admin.bomb"), .note = L::translate("admin.bomb.note"), .back = openMatch};
    page.fields = {
        {.label  = label("bombPlant.winningScore"),
         .number = [](Config& c) -> int& { return c.bombPlant.winningScore; },
         .range  = BombPlantRules::WINNING_SCORE},
        {.label = label("bombPlant.overtime"), .flag = [](Config& c) -> bool& { return c.bombPlant.overtime; }},
    };
    SettingsForm::open(player, std::move(page));
}

void openDeathmatchRules(Player& player) {
    SettingsForm::Page page{
        .title = L::translate("admin.deathmatch"), .note = L::translate("admin.deathmatch.note"), .back = openMatch
    };
    page.fields = {
        {.label  = label("deathmatch.winningScore"),
         .number = [](Config& c) -> int& { return c.deathmatch.winningScore; },
         .range  = DeathmatchRules::WINNING_SCORE},
        {.label  = label("deathmatch.matchMinutes"),
         .number = [](Config& c) -> int& { return c.deathmatch.matchSeconds; },
         .range  = DeathmatchRules::MATCH,
         .unit   = 60},
        {.label = label("deathmatch.healthPacks"), .flag = [](Config& c) -> bool& { return c.deathmatch.healthPacks; }},
        {.label  = label("deathmatch.healthPackSeconds"),
         .number = [](Config& c) -> int& { return c.deathmatch.healthPackSeconds; },
         .range  = DeathmatchRules::HEALTH_PACK,
         .step   = 5},
    };
    SettingsForm::open(player, std::move(page));
}

void addRules(Page& page, Room& room) {
    auto const& settings = MatchSettings::get();
    page.headings.push_back({Place::Left, L::translate(inMatch(room) ? "admin.rules.next_match" : "admin.rules")});
    page.headings.push_back({Place::Right, ""});
    if (room.gameMode() == GameModeEnum::BombPlant) {
        auto const& rules = settings.bombPlant;
        page.cards.push_back(
            {.place   = Place::Left,
             .name    = L::translate("admin.bomb"),
             .onClick = openBombPlantRules,
             .detail =
                 L::translate(rules.overtime ? "admin.bomb.sub" : "admin.bomb.sub.no_overtime", rules.winningScore)}
        );
    } else {
        auto const& rules = settings.deathmatch;
        page.cards.push_back(
            {.place   = Place::Left,
             .name    = L::translate("admin.deathmatch"),
             .onClick = openDeathmatchRules,
             .detail  = L::translate("admin.deathmatch.sub", rules.winningScore, rules.matchSeconds / 60)}
        );
    }
    bool on = settings.autoStart;
    page.cards.push_back(
        {.place   = Place::Right,
         .name    = L::translate("admin.auto_start"),
         .onClick = change([on](Config& config) { config.autoStart = !on; }),
         .detail  = L::translate(on ? "admin.auto_start.on" : "admin.auto_start.off"),
         .state   = on ? CardState::Owned : CardState::Available}
    );
}

// One map below the other, or next to each other.
void addRotation(Page& page, bool sideBySide) {
    constexpr Place COLUMNS[] = {Place::Column1, Place::Column2, Place::Column3};
    auto const&     rotation  = MatchSettings::get().mapRotation;
    std::size_t     index     = 0;
    for (auto const& [id, map] : MapRegister::availableMaps()) {
        auto place = std::ranges::find(rotation, id);
        bool in    = place != rotation.end();
        page.cards.push_back(
            {.place = sideBySide ? COLUMNS[index++ % std::size(COLUMNS)] : Place::Column3,
             .name  = map.name,
             .onClick =
                 change([id = id, in](Config& config) { // as the page showed it: another admin may have been faster
                     if (std::ranges::contains(config.mapRotation, id) == in) AdminSettings::toggleMap(config, id);
                 }),
             .detail = in ? L::translate("admin.rotation.place", place - rotation.begin() + 1)
                          : L::translate("admin.rotation.out"),
             .state  = in ? CardState::Owned : CardState::Available}
        );
    }
}

// ---- match ----
void askToStop(Player& player) {
    Page page;
    page.headings = {{Place::Left, L::translate("admin.match.stop.ask")}, {Place::Right, ""}};
    page.cards.push_back(
        {.place   = Place::Left,
         .name    = L::translate("command.force_stop"),
         .onClick = action([](Player& p) { return RoomCommand::forcestop(Rooms::of(p)); }, nullptr),
         .state   = CardState::Danger}
    );
    page.cards.push_back(
        {.place = Place::Right, .name = L::translate("admin.cancel"), .onClick = [](Player& p) { openMatch(p, ""); }}
    );
    show(player, Tab::Match, std::move(page));
}

void addRunningMatch(Page& page, Room& room) {
    int  id        = room.gameMapId();
    auto map       = MapRegister::hasMap(id) ? MapRegister::getMap(id).name : std::string();
    auto mode      = L::translate(cat("mode.", toString(room.gameMode())));
    int  attackers = (int)room.variables().number("attacker_score", 0), defenders = (int)room.variables().number("defender_score", 0);
    page.headings.push_back({Place::Score, L::translate("admin.match.score", mode, map, attackers, defenders)});
    page.cards.push_back(
        {.place   = Place::Wide,
         .name    = L::translate("command.force_stop"),
         .onClick = askToStop,
         .detail  = L::translate("admin.match.stop.sub"),
         .state   = CardState::Danger}
    );
    page.headings.push_back({Place::Column1, L::translate("admin.rotation")});
    page.headings.push_back({Place::Column2, ""});
    page.headings.push_back({Place::Column3, ""});
    addRotation(page, true);
}

void addNextMatch(Page& page, Room& room) {
    auto reopen = [](Player& p) { openMatch(p, ""); };
    page.cards.push_back(
        {.place   = Place::Wide,
         .name    = L::translate("command.force_start"),
         .onClick = action(
             [](Player& p) {
                 // While the page was open: the command would start the match over.
                 Room& room = Rooms::of(p);
                 return inMatch(room) ? CommandResult::fail(L::translate("admin.match.running"))
                                      : RoomCommand::forcestart(room);
             },
             nullptr
         ),
         .state = CardState::Start}
    );
    page.headings.push_back({Place::Column1, L::translate("admin.mode")});
    for (auto mode : kAllGameModes) {
        page.cards.push_back(
            {.place   = Place::Column1,
             .name    = L::translate(cat("mode.", toString(mode))),
             .onClick = action([mode](Player& p) { return RoomCommand::settingGamemode(Rooms::of(p), toString(mode)); }, reopen),
             .state   = mode == room.gameMode() ? CardState::Owned : CardState::Available}
        );
    }
    page.headings.push_back({Place::Column2, L::translate("admin.map")});
    for (auto const& [id, map] : MapRegister::availableMaps()) {
        page.cards.push_back(
            {.place   = Place::Column2,
             .name    = map.name,
             .onClick = action([id = id](Player& p) { return RoomCommand::settingMap(Rooms::of(p), id); }, reopen),
             .detail  = map.author.empty() ? "" : L::translate("menu.map.author", map.author),
             .state   = id == room.gameMapId() ? CardState::Owned : CardState::Available}
        );
    }
    page.headings.push_back({Place::Column3, L::translate("admin.rotation")});
    addRotation(page, false);
}

void openMatch(Player& player, std::string const& result) {
    Page  page{.result = result};
    Room& room = Rooms::of(player);
    if (room.id() == kLobbyRoom) return show(player, Tab::Match, std::move(page));
    if (inMatch(room)) addRunningMatch(page, room);
    else addNextMatch(page, room);
    addRules(page, room);
    show(player, Tab::Match, std::move(page));
}

// ---- teams ----
void openPlayer(Player& viewer, std::string const& name) {
    auto* target = findPlayerByName(name);
    if (!target) {
        sendMessage(viewer, cat(FC::Red, L::translate("menu.player.gone", name)));
        openTeams(viewer);
        return;
    }
    auto choose = [name](Player& p, std::string const& team) {
        if (!mayUse(p)) return;
        auto* chosen = findPlayerByName(name);
        auto  result = chosen ? RoomCommand::adminSelectTeam({chosen}, team)
                              : CommandResult::fail(L::translate("menu.player.gone", name));
        sendMessage(p, result.success ? result.message : cat(FC::Red, result.message)); // also when it counts
        openTeams(p);
    };
    Page page{
        .headings = {{Place::Left, cat(FC::White, name)}, {Place::Right, ""}}
    };
    for (auto const& team : MenuPages::teamCards(MenuPages::shownTeam(*target), std::nullopt, choose)) {
        page.cards.push_back(
            {.place     = page.cards.size() % 2 == 0 ? Place::Left : Place::Right,
             .name      = team.name,
             .onClick   = team.onClick,
             .state     = team.current ? CardState::Owned : CardState::Available,
             .nameColor = team.nameColor}
        );
    }
    show(viewer, Tab::Teams, std::move(page));
}

void addTeam(
    Page&                           page,
    Place                           place,
    std::string const&              title,
    char const*                     color,
    std::vector<std::string> const& names
) {
    page.cards.push_back(
        {.place     = place,
         .name      = cat(title, " ", std::to_string(names.size())),
         .state     = CardState::Heading,
         .nameColor = color}
    );
    auto bots = BotManager::list();
    for (auto const& name : names) {
        if (std::ranges::contains(bots, name)) {
            page.cards.push_back(
                {.place   = place,
                 .name    = cat(name, "  ", FC::Red, "×"),
                 .onClick = action([name](Player&) { return BotCommand::removeBot(name); }, openTeams),
                 .state   = CardState::Danger}
            );
        } else {
            page.cards.push_back({.place = place, .name = name, .onClick = [name](Player& p) { openPlayer(p, name); }});
        }
    }
}

void addBotCard(Page& page, Place place, TeamEnum team) {
    page.cards.push_back(
        {.place     = place,
         .name      = L::translate("admin.bots.add"),
         .onClick   = action([team](Player& p) { return BotCommand::addBots(Rooms::of(p), team, 1, location(p)); }, openTeams),
         .state     = CardState::Add,
         .nameColor = FC::Gray}
    );
}

void openTeams(Player& player) {
    Room& room   = Rooms::of(player);
    if (room.id() == kLobbyRoom) return show(player, Tab::Teams, Page{});
    bool filled  = MatchSettings::get().rooms.autoBots; // none can be added by hand
    auto names  = TeamLists::collect(room);
    bool active = BotBrain::isActive();
    Page page{.lists = true};
    page.cards.push_back(
        {.place   = Place::Wide,
         .name    = L::translate(active ? "admin.bots.active" : "admin.bots.passive"),
         .onClick = action([active](Player&) { return BotCommand::setBotsActive(!active); }, openTeams),
         .state   = active ? CardState::Owned : CardState::Available}
    );
    addTeam(
        page,
        Place::List1,
        MenuPages::teamName(TeamEnum::Attacker),
        teamColor(TeamEnum::Attacker),
        names.attackers
    );
    if (!filled) addBotCard(page, Place::List1, TeamEnum::Attacker);
    addTeam(
        page,
        Place::List2,
        MenuPages::teamName(TeamEnum::Defender),
        teamColor(TeamEnum::Defender),
        names.defenders
    );
    if (!filled) addBotCard(page, Place::List2, TeamEnum::Defender);
    if (!inMatch(room)) addTeam(page, Place::List3, L::translate("team.auto"), FC::White, names.undecided);
    addTeam(
        page,
        Place::List3,
        MenuPages::teamName(TeamEnum::Spectator),
        teamColor(TeamEnum::Spectator),
        names.spectators
    );
    show(player, Tab::Teams, std::move(page));
}

// ---- weapons to try ----
// The menu stays closed after a choice: the weapon is what the player wants to look at now.
void openWeapons(Player& player) {
    if (inSmallLobby(player)) return show(player, Tab::Weapons, Page{});
    if (!DebugWeaponCommand::allowed(player)) { // since the page with this tab was opened
        openMatch(player, cat(FC::Red, L::translate("debug.in_match")));
        return;
    }
    Page page{.result = L::translate("admin.weapons.note"), .lists = true};
    page.cards.push_back(
        {.place   = Place::Wide,
         .name    = L::translate("admin.weapons.clear"),
         .onClick = action([](Player& p) { return DebugWeaponCommand::clear({&p}); }, nullptr, true),
         .state   = CardState::Danger}
    );
    auto addList = [&](Place place, char const* title, ShopCategoryId category) {
        page.cards.push_back({.place = place, .name = L::translate(title), .state = CardState::Heading});
        for (auto const* product : ShopCatalogLookup::getProductsByCategory(category)) {
            page.cards.push_back(
                {.place   = place,
                 .name    = product->name,
                 .onClick = action(
                     [id = product->productId](Player& p) { return DebugWeaponCommand::give({&p}, id); },
                     nullptr,
                     true
                 )}
            );
        }
    };
    addList(Place::List1, "admin.weapons.secondary", ShopCategoryId::Secondary);
    addList(Place::List2, "admin.weapons.primary", ShopCategoryId::Primary);
    addList(Place::List3, "admin.weapons.throwable", ShopCategoryId::Throwable);
    show(player, Tab::Weapons, std::move(page));
}

// ---- rooms ----
std::string roomMode(GameModeEnum mode) { return L::translate(cat("mode.", toString(mode))); }

void openAddRoom(Player& player) {
    Page page;
    page.headings = {{Place::Column1, L::translate("admin.room.new")}, {Place::Column2, ""}, {Place::Column3, ""}};
    constexpr Place COLUMNS[] = {Place::Column1, Place::Column2};
    for (std::size_t column = 0; auto mode : kAllGameModes) {
        auto place = COLUMNS[column++ % std::size(COLUMNS)];
        for (auto const& [id, map] : MapRegister::availableMaps()) {
            page.cards.push_back(
                {.place   = place,
                 .name    = map.shortName,
                 .onClick = action([mode, id = id](Player&) { return RoomCommand::addRoom(toString(mode), id); }, openRooms, true),
                 .detail  = roomMode(mode),
                 .state   = CardState::Add}
            );
        }
    }
    page.cards.push_back({.place = Place::Column3, .name = L::translate("admin.room.back"), .onClick = openRooms});
    show(player, Tab::Rooms, std::move(page));
}

void openRoom(Player& player, int number);

void askToClose(Player& player, int number) {
    Page page;
    page.headings = {{Place::Left, L::translate("admin.room.close.ask")}, {Place::Right, ""}};
    page.cards.push_back(
        {.place   = Place::Left,
         .name    = L::translate("admin.room.close"),
         .onClick = action([number](Player&) { return RoomCommand::removeRoom(number); }, openRooms, true),
         .state   = CardState::Danger}
    );
    page.cards.push_back(
        {.place = Place::Right, .name = L::translate("admin.cancel"), .onClick = [number](Player& p) { openRoom(p, number); }}
    );
    show(player, Tab::Rooms, std::move(page));
}

void openRoom(Player& player, int number) {
    auto* room = Rooms::find(number - 1);
    if (!room) return openRooms(player); // closed since the page was shown
    auto reopen = [number](Player& p) { openRoom(p, number); };
    auto onRoom = [number](CommandResult (*run)(Room&)) {
        return [number, run](Player&) {
            auto* room = Rooms::find(number - 1);
            return room ? run(*room) : CommandResult::fail(L::translate("command.unknown_room", number));
        };
    };

    Page page{.result = RoomText::people(*room)};
    page.headings = {{Place::Left, cat(FC::White, RoomText::name(*room))}, {Place::Right, ""}};
    bool here = Rooms::of(player).id() == room->id();
    page.cards.push_back(
        {.place   = Place::Left,
         .name    = L::translate("admin.room.enter"),
         .onClick = action([number](Player& p) { return RoomCommand::joinRoom({&p}, number); }, reopen),
         .state   = here ? CardState::Owned : CardState::Available}
    );
    if (inMatch(*room)) {
        page.cards.push_back(
            {.place   = Place::Right,
             .name    = L::translate("command.force_stop"),
             .onClick = action(onRoom(RoomCommand::forcestop), reopen),
             .state   = CardState::Danger}
        );
    } else {
        page.cards.push_back(
            {.place = Place::Right, .name = L::translate("command.force_start"),
             .onClick = action(onRoom(RoomCommand::forcestart), reopen), .state = CardState::Start}
        );
        for (auto mode : kAllGameModes) {
            if (mode == room->gameMode()) continue;
            page.cards.push_back(
                {.place   = Place::Left,
                 .name    = L::translate("admin.room.to_mode", roomMode(mode)),
                 .onClick = action(
                     [number, mode](Player&) {
                         auto* room = Rooms::find(number - 1);
                         return room ? RoomCommand::settingGamemode(*room, toString(mode))
                                     : CommandResult::fail(L::translate("command.unknown_room", number));
                     },
                     reopen
                 )}
            );
        }
    }
    if (room->id() != kFirstRoom) {
        page.cards.push_back(
            {.place   = Place::Right,
             .name    = L::translate("admin.room.close"),
             .onClick = [number](Player& p) {
                 auto* room = Rooms::find(number - 1);
                 if (room && MemberManager::people(room->id()).total() > 0) return askToClose(p, number);
                 if (mayUse(p)) {
                     auto result = RoomCommand::removeRoom(number);
                     sendMessage(p, result.success ? result.message : cat(FC::Red, result.message));
                     openRooms(p);
                 }
             },
             .state = CardState::Danger}
        );
    }
    page.cards.push_back({.place = Place::Left, .name = L::translate("admin.room.back"), .onClick = openRooms});
    show(player, Tab::Rooms, std::move(page));
}

void addSwitch(Page& page, Place place, char const* name, bool on, bool MatchSettings::RoomRules::* field) {
    page.cards.push_back(
        {.place   = place,
         .name    = L::translate(name),
         .onClick = [on, field](Player& p) {
             auto result = AdminSettings::change(p, [=](Config& config) { config.rooms.*field = !on; });
             if (!result.ok) sendMessage(p, cat(FC::Red, result.text));
             openRooms(p);
         },
         .detail = L::translate(on ? "admin.on" : "admin.off"),
         .state  = on ? CardState::Owned : CardState::Available}
    );
}

void openRooms(Player& player) {
    Page page;
    auto const here = Rooms::of(player).id();
    for (int slot = 0; slot < kMaxRooms; ++slot) {
        auto place  = slot % 2 == 0 ? Place::Left : Place::Right;
        int  number = slot + 1;
        if (auto* room = Rooms::find(slot)) {
            page.cards.push_back(
                {.place   = place,
                 .name    = RoomText::name(*room),
                 .onClick = [number](Player& p) { openRoom(p, number); },
                 .detail  = RoomText::people(*room),
                 .state   = slot == here ? CardState::Owned : CardState::Available}
            );
        } else {
            page.cards.push_back(
                {.place   = place,
                 .name    = L::translate("admin.room.closed", number),
                 .onClick = openAddRoom,
                 .detail  = L::translate("admin.room.add"),
                 .state   = CardState::Add}
            );
        }
    }
    auto const& rules = MatchSettings::get().rooms;
    addSwitch(page, Place::Right, "admin.auto_rooms", rules.autoRooms, &MatchSettings::RoomRules::autoRooms);
    addSwitch(page, Place::Left, "admin.auto_bots", rules.autoBots, &MatchSettings::RoomRules::autoBots);
    show(player, Tab::Rooms, std::move(page));
}

} // namespace

void open(Player& player) {
    if (inSmallLobby(player)) openRooms(player);
    else openMatch(player, "");
}

} // namespace xbf::game::AdminMenu
