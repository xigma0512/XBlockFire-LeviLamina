// The rules an admin sets in the game (match.json): who may do it, what is saved, and from when on it counts.

#include "GameTest.h"

#include "xbf/game/core/AdminSettings.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"

#include "xbf/api/Items.h"
#include "xbf/api/SafeFile.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

using namespace xbf;
using namespace xbf::game;
using namespace check;

using MatchSettings::Config;

namespace {

fake::Actor& joinAdmin(std::string const& name) {
    auto& admin = fake::join(name);
    admin.op    = true;
    return admin;
}

void reload() {
    fake::disable();
    fake::ticks();
    fake::enable();
    fake::ticks(10);
}

int  clocks(fake::Actor& player) { return fake::countItems(player, ItemIds::AdminMenu); }
int  compasses(fake::Actor& player) { return fake::countItems(player, ItemIds::LobbyMenu); }
bool reads(fake::Actor const& player, std::string const& text) { return player.subtitle.find(text) != std::string::npos; }

bool notes(AdminSettings::Result const& result, std::string const& text) {
    return std::ranges::any_of(result.notes, [&](auto const& note) { return note.contains(text); });
}

} // namespace

TEST("settings: without a file, everything is as it always was") {
    Game        game;
    auto const& config = MatchSettings::get();
    CHECK(config.autoStart);
    CHECK_EQ(config.autoStartPlayers, 10);
    CHECK_EQ(config.autoStartSeconds, 20);
    auto const& bomb = config.bombPlant;
    CHECK_EQ(bomb.winningScore, 5);
    CHECK_EQ(bomb.switchSidesAfter(), 4);
    CHECK(bomb.overtime);
    CHECK_EQ(bomb.OVERTIME_LEAD, 2);
    CHECK_EQ(bomb.overtimeMaxScore(), 10);
    CHECK_EQ(bomb.firstBuyingSeconds, 20);
    CHECK_EQ(bomb.buyingSeconds, 10);
    CHECK_EQ(bomb.roundSeconds, 120);
    CHECK_EQ(bomb.c4Seconds, 50);
    CHECK((bomb.pointLimits == std::vector{8, 20, 33, 35}));
    CHECK_EQ(config.deathmatch.winningScore, 50);
    CHECK_EQ(config.deathmatch.matchSeconds, 600);
    CHECK_EQ(config.deathmatch.respawnSeconds, 5);
    CHECK(config.deathmatch.healthPacks);
    CHECK_EQ(config.deathmatch.healthPackSeconds, 15);
    auto copy = config;
    CHECK(MatchSettings::correct(copy).empty());
}

TEST("settings: an admin's change is used, saved, and still there after a restart") {
    Game  game;
    auto& ann    = joinAdmin("Ann");
    auto  result = AdminSettings::change(ann, [](Config& config) {
        config.autoStart              = false;
        config.bombPlant.winningScore = 13;
        config.bombPlant.pointLimits  = {15, 25};
        config.deathmatch.winningScore = 30;
        config.mapRotation            = {4, 2};
    });
    CHECK(result.ok);
    CHECK(result.text.contains("立即生效"));
    CHECK_EQ(MatchSettings::get().bombPlant.winningScore, 13);
    CHECK(result.notes.empty());

    reload();
    auto const& config = MatchSettings::get();
    CHECK(!config.autoStart);
    CHECK_EQ(config.bombPlant.winningScore, 13);
    CHECK((config.bombPlant.pointLimits == std::vector{15, 25}));
    CHECK_EQ(config.deathmatch.winningScore, 30);
    CHECK((config.mapRotation == std::vector{4, 2}));
    CHECK_EQ(fake::logged("W "), 0);
}

TEST("settings: nobody else changes anything, also who has been an admin until now") {
    Game  game;
    auto& ann  = joinAdmin("Ann");
    auto& bob  = fake::join("Bob");
    auto  edit = [](Config& config) { config.bombPlant.winningScore = 9; };
    ann.op     = false; // with the form still open
    for (auto* player : {&ann, &bob}) {
        auto result = AdminSettings::change(*player, edit);
        CHECK(!result.ok);
        CHECK(result.text.contains("沒有權限"));
    }
    CHECK_EQ(MatchSettings::get().bombPlant.winningScore, 5);
    CHECK(fake::world().configs.empty());
}

TEST("settings: the admin reads when the file could not be written") {
    Game  game;
    auto& ann                = joinAdmin("Ann");
    fake::world().diskFull   = true;
    auto  result             = AdminSettings::change(ann, [](Config& config) { config.deathmatch.respawnSeconds = 3; });
    CHECK(result.ok);
    CHECK(notes(result, "寫入失敗"));
    CHECK_EQ(MatchSettings::get().deathmatch.respawnSeconds, 3);
}

TEST("settings: impossible values, by hand or against each other, become possible ones") {
    Game game;
    fake::setConfig<Config>("match.json", [](Config& config) {
        config.autoStartSeconds             = -1;
        config.bombPlant.winningScore       = 1; // the sides could not change
        config.bombPlant.firstBuyingSeconds = 0;
        config.bombPlant.buyingSeconds      = 9999;
        config.bombPlant.roundSeconds       = 1;
        config.bombPlant.c4Seconds          = 0;
        config.bombPlant.pointLimits        = {-5, 1000};
        config.deathmatch.winningScore      = 1000;
        config.deathmatch.matchSeconds      = 0;
        config.deathmatch.respawnSeconds    = -1;
        config.deathmatch.healthPackSeconds = 0;
    });
    reload();
    auto const& config = MatchSettings::get();
    CHECK_EQ(config.autoStartSeconds, 5);
    CHECK_EQ(config.bombPlant.winningScore, 2);
    CHECK_EQ(config.bombPlant.firstBuyingSeconds, 5);
    CHECK_EQ(config.bombPlant.buyingSeconds, 120);
    CHECK_EQ(config.bombPlant.roundSeconds, 30);
    CHECK_EQ(config.bombPlant.c4Seconds, 15);
    CHECK((config.bombPlant.pointLimits == std::vector{0, 60}));
    CHECK_EQ(config.deathmatch.winningScore, 99);
    CHECK_EQ(config.deathmatch.matchSeconds, 60);
    CHECK_EQ(config.deathmatch.respawnSeconds, 1);
    CHECK_EQ(config.deathmatch.healthPackSeconds, 5);
    CHECK_EQ(fake::logged("bombPlant.winningScore: 1 is not possible, using 2"), 1);

    Config empty;
    empty.bombPlant.pointLimits.clear();
    MatchSettings::correct(empty);
    CHECK((empty.bombPlant.pointLimits == std::vector{8, 20, 33, 35}));
}

TEST("settings: a file is replaced as a whole, or not at all") {
    namespace fs = std::filesystem;
    auto folder  = fs::temp_directory_path() / ("xblockfire-test-settings-" + std::to_string(std::random_device{}())); // tests may run twice at once
    auto path    = folder / "match.json";
    auto text    = [&] {
        std::ifstream file(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    CHECK(!replaceFile(path, "no folder"));
    fs::create_directories(folder);
    CHECK(replaceFile(path, "the first, a long one"));
    CHECK(replaceFile(path, "second"));
    CHECK_EQ(text(), "second");
    CHECK(!fs::exists(folder / "match.json.tmp"));

    fs::create_directories(folder / "match.json.tmp"); // cannot be written
    CHECK(!replaceFile(path, "third"));
    CHECK_EQ(text(), "second");
    fs::remove_all(folder, ignored);
}

TEST("settings: the map rotation, one map after the other") {
    Config config;
    AdminSettings::toggleMap(config, 2);
    CHECK((config.mapRotation == std::vector{0, 3, 4, 5}));
    AdminSettings::toggleMap(config, 2);
    CHECK((config.mapRotation == std::vector{0, 3, 4, 5, 2}));
    for (int id : {0, 3, 4, 5, 2}) AdminSettings::toggleMap(config, id);
    CHECK(config.mapRotation.empty());
}

// ---- the start ----

TEST("auto-start: switched off, only an admin starts, and the players read it") {
    for (auto [mode, name] : {std::pair{GameModeEnum::BombPlant, "bombplant"}, std::pair{GameModeEnum::Deathmatch, "deathmatch"}}) {
        Game  game;
        auto& ann = joinAdmin("Ann");
        auto& bob = fake::join("Bob");
        game.setMode(mode);
        AdminSettings::change(ann, [](Config& config) { config.autoStartPlayers = 2; });
        fake::ticks(5 * SECOND);
        CHECK(reads(bob, "即將開始"));
        AdminSettings::change(ann, [](Config& config) { config.autoStart = false; }); // in the middle of the countdown
        fake::ticks(60 * SECOND);
        CHECK(PhaseManager::inLobby());
        for (auto* player : {&ann, &bob}) CHECK(reads(*player, "等待管理員開始"));

        // on again: the whole countdown
        AdminSettings::change(ann, [](Config& config) { config.autoStart = true; });
        fake::ticks(19 * SECOND);
        CHECK(PhaseManager::inLobby());
        AdminSettings::change(ann, [](Config& config) { config.autoStart = false; });
        fake::ticks(5);
        game.start();
        CHECK(runUntil(std::string(name) + ".action", 40 * SECOND));
    }
}

TEST("auto-start: another countdown begins anew, also while it runs") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    fake::join("Bob");
    AdminSettings::change(ann, [](Config& config) { config.autoStartPlayers = 2; });
    fake::ticks(15 * SECOND);
    AdminSettings::change(ann, [](Config& config) { config.autoStartSeconds = 30; });
    fake::ticks(5);
    CHECK(reads(ann, "§a30§7 秒"));
    fake::ticks(28 * SECOND);
    CHECK(PhaseManager::inLobby());
    AdminSettings::change(ann, [](Config& config) { config.autoStartSeconds = 5; });
    fake::ticks(4 * SECOND);
    CHECK(PhaseManager::inLobby());
    fake::ticks(2 * SECOND);
    CHECK(!PhaseManager::inLobby());
}

// ---- the clock ----

TEST("lobby items: the compass for everybody, the clock for admins, as soon as they are") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    auto& bob = fake::join("Bob");
    fake::ticks(2 * SECOND);
    CHECK_EQ(clocks(ann), 1);
    CHECK_EQ(clocks(bob), 0);
    CHECK(typeOf(ann.inventory[ADMIN_MENU_SLOT]) == ItemIds::AdminMenu);
    for (auto* player : {&ann, &bob}) CHECK_EQ(compasses(*player), 1);

    ann.op = false;
    bob.op = true;
    fake::ticks(2 * SECOND);
    CHECK_EQ(clocks(ann), 0);
    CHECK_EQ(clocks(bob), 1);
    for (auto* player : {&ann, &bob}) CHECK_EQ(compasses(*player), 1);
}

TEST("lobby items: none in a match, not even for a new admin, and back after it") {
    for (auto [mode, name] : {std::pair{GameModeEnum::BombPlant, "bombplant"}, std::pair{GameModeEnum::Deathmatch, "deathmatch"}}) {
        Game  game;
        auto& ann = game.attacker("Ann");
        auto& cid = game.defender("Cid");
        ann.op    = true;
        game.setMode(mode);
        game.start();
        CHECK(runUntil(std::string(name) + ".action", 40 * SECOND));
        cid.op = true;
        fake::ticks(3 * SECOND);
        for (auto* player : {&ann, &cid}) CHECK_EQ(clocks(*player), 0);
        game.stop(false);
        CHECK(runUntil(std::string(name) + ".idle", 20));
        fake::ticks(2 * SECOND);
        for (auto* player : {&ann, &cid}) {
            CHECK_EQ(clocks(*player), 1);
            CHECK_EQ(compasses(*player), 1);
        }
    }
}
