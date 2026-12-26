// The match records in data/matches/: what a line says, and that it says the same as the results page.

#include "GameTest.h"

#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Property.h"

#include "nlohmann/json.hpp"

#include <fstream>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

using Line = nlohmann::json;

std::vector<std::filesystem::path> files() {
    std::vector<std::filesystem::path> found;
    std::error_code                    none;
    for (auto const& entry : std::filesystem::directory_iterator(fake::dataFolder() / "matches", none)) found.push_back(entry.path());
    std::ranges::sort(found);
    return found;
}

std::string content(std::filesystem::path const& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

// The lines of the only file there is, of one type or all.
std::vector<Line> lines(std::string const& type = "") {
    std::vector<Line> found;
    auto              all = files();
    CHECK_EQ(all.size(), 1u);
    if (all.empty()) return found;
    std::istringstream text(content(all[0]));
    for (std::string line; std::getline(text, line);) {
        auto json = Line::parse(line, nullptr, false);
        CHECK(json.is_object());
        if (json.is_object() && (type.empty() || json["type"] == type)) found.push_back(json);
    }
    return found;
}

// Of the only line of this type; null when there is none or more.
Line only(std::string const& type) {
    auto found = lines(type);
    CHECK_EQ(found.size(), 1u);
    return found.size() == 1 ? found[0] : Line{{"winner", ""}, {"reason", ""}, {"result", ""}};
}

void plant(fake::Actor& player) {
    fake::world().blocks[{(int)std::floor(player.pos.x), 80, (int)std::floor(player.pos.z)}] = "minecraft:redstone_block";
    fake::select(player, *findItem(player, ItemIds::C4));
    fake::ticks(1 * SECOND);
    fake::use(player);
    CHECK(runUntil("bombplant.c4planted", 10 * SECOND));
    fake::release(player);
}

} // namespace

TEST("record: a round of bomb plant with kills") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    BotManager::add(TeamEnum::Defender);
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    CHECK(files().empty());
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(fake::logged("Match record: "), 1);

    auto match = only("match");
    CHECK_EQ(match["mode"], "BombPlant");
    CHECK_EQ(match["map"], 0);
    CHECK_EQ(match["version"], "test");
    CHECK_EQ(match["rules"]["winningScore"], 5);
    CHECK_EQ(match["rules"]["pointLimits"], (Line{10, 20, 33, 40}));
    auto round = only("round");
    CHECK_EQ(round["round"], 1);
    CHECK_EQ(round["players"].size(), 3u);
    CHECK_EQ(round["players"][0], (Line{{"id", "p1"}, {"team", "Attacker"}, {"bot", false}}));
    CHECK_EQ(round["players"][1]["team"], "Defender");
    CHECK_EQ(round["players"][2]["bot"], true);

    fake::ticks(2 * SECOND);
    fake::select(cid, 1);
    shootDown(ann, cid);
    auto kill = only("kill");
    CHECK_EQ(kill["round"], 1);
    CHECK(kill["t"] > 2);
    CHECK(kill["t"] < 10);
    CHECK_EQ(kill["weapon"], "glock17");
    CHECK_EQ(kill["headshot"], true);
    CHECK_EQ(kill["distance"], 2);
    CHECK_EQ(kill["killer"]["id"], "p1");
    CHECK_EQ(kill["killer"]["bot"], false);
    CHECK_EQ(kill["victim"]["id"], "p2");
    CHECK_EQ(kill["victim"]["team"], "Defender");
    CHECK_EQ(kill["victim"]["pos"].size(), 3u);
    CHECK_EQ(kill["victim"]["item"], "glock17");
    CHECK(!kill.contains("decided"));
    CHECK(lines("round_end").empty());

    // The rest dies of something else, with nothing or a knife in the hand.
    auto& bot = *fake::ofType("minecraft:player").back();
    CHECK(bot.simulated);
    fake::select(bot, 2);
    fake::hurt(bot, nullptr, 1000);
    CHECK(runUntil("bombplant.roundend", 40));
    kill = lines("kill").back();
    CHECK(kill["killer"].is_null());
    CHECK(kill["distance"].is_null());
    CHECK_EQ(kill["weapon"], "");
    CHECK_EQ(kill["victim"]["item"], ItemIds::Knife);
    CHECK_EQ(kill["victim"]["bot"], true);
    CHECK_EQ(only("round_end")["winner"], "Attacker");
    CHECK_EQ(only("round_end")["reason"], "eliminated");

    // Whoever dies now does not change the result.
    fake::select(ann, 8);
    fake::hurt(ann, nullptr, 1000);
    fake::ticks(10);
    kill = lines("kill").back();
    CHECK_EQ(kill["decided"], true);
    CHECK_EQ(kill["round"], 1);
    CHECK_EQ(kill["victim"]["item"], "");
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(lines("round").size(), 2u);
    CHECK_EQ(lines("round").back()["round"], 2);
    CHECK_EQ(lines("round_end").size(), 1u);

    game.stop(false);
    CHECK(runUntil("bombplant.idle", 20));
    CHECK_EQ(lines().back(), (Line{{"type", "end"}, {"result", "stopped"}, {"winner", nullptr}, {"attackerScore", 1}, {"defenderScore", 0}}));
    fake::hurt(ann, nullptr, 1000);
    fake::ticks(20);
    CHECK_EQ(lines("kill").size(), 3u); // not in the lobby

    auto text = content(files()[0]);
    for (auto secret : {"Ann", "Cid", "Bot1", ann.xuid.c_str()}) CHECK(text.find(secret) == std::string::npos);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("record: who gets a team while the others are buying is not in the round yet") {
    Game game;
    game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    BotManager::add(TeamEnum::Defender);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(only("round")["players"].size(), 2u);
    CHECK(runUntil("bombplant.roundend", 125 * SECOND));
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(lines("round").back()["players"].size(), 3u);
}

TEST("record: planting, and the explosion") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(ann);
    auto line = only("plant");
    CHECK_EQ(line["player"]["id"], "p1");
    CHECK_EQ(line["player"]["pos"][0], std::round(ann.pos.x * 100.0) / 100.0);
    CHECK_EQ(line["round"], 1);
    CHECK_EQ(MatchStats::get("Ann").plants, 1);
    cid.pos = math::add(ann.pos, Vec3{100, 0, 0}); // survives
    CHECK(runUntil("bombplant.roundend", 60 * SECOND));
    CHECK_EQ(only("round_end")["reason"], "exploded");
    CHECK_EQ(only("round_end")["winner"], "Attacker");
    CHECK_EQ(only("kill")["weapon"], "c4");
}

TEST("record: defusing") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(ann);
    cid.pos = ann.pos;
    fake::select(cid, *findItem(cid, ItemIds::Defuser));
    fake::use(cid);
    CHECK(runUntil("bombplant.roundend", 10 * SECOND));
    CHECK_EQ(only("defuse")["player"]["id"], "p2");
    CHECK_EQ(only("round_end")["reason"], "defused");
    CHECK_EQ(only("round_end")["winner"], "Defender");
    CHECK_EQ(MatchStats::get("Cid").defuses, 1);
}

TEST("record: a round that is over by time, and a team that leaves") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.roundend", 150 * SECOND));
    CHECK_EQ(only("round_end")["reason"], "time");
    CHECK_EQ(only("round_end")["winner"], "Defender");
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::leave(cid);
    CHECK(runUntil("bombplant.gameover", 20));
    CHECK_EQ(lines("round_end").back()["reason"], "left");
    auto end = only("end");
    CHECK_EQ(end["result"], "finished");
    CHECK_EQ(end["winner"], "Attacker");
    CHECK_EQ(end["attackerScore"], score("attacker"));
    CHECK_EQ(end["defenderScore"], 1);
    fake::hurt(ann, nullptr, 1000);
    fake::ticks(20);
    CHECK_EQ(lines().back()["type"], "end"); // not after the match either
}

TEST("record: planting in the moment the round is decided does not count") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::world().blocks[{(int)std::floor(ann.pos.x), 80, (int)std::floor(ann.pos.z)}] = "minecraft:redstone_block";
    fake::select(ann, 3);
    fake::ticks(1 * SECOND);
    fake::use(ann);
    int ticks = 0; // until the C4 is planted, from a first attempt
    while (fake::ofType(EntityIds::PlantedC4).empty() && ticks < 10 * SECOND) fake::ticks(), ++ticks;
    CHECK(ticks < 10 * SECOND);

    fake::reset();
    fake::enable();
    fake::ticks(10);
    auto& eve = game.attacker("Eve");
    auto& dan = game.defender("Dan");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::world().blocks[{(int)std::floor(eve.pos.x), 80, (int)std::floor(eve.pos.z)}] = "minecraft:redstone_block";
    fake::select(eve, 3);
    fake::ticks(1 * SECOND);
    fake::use(eve);
    fake::ticks(ticks - 2);
    prop::setAlive(dan, false); // the next tick decides the round
    fake::ticks(3);
    CHECK_EQ(fake::ofType(EntityIds::PlantedC4).size(), 1u);
    CHECK_EQ(MatchStats::get("Eve").plants, 0);
    CHECK(lines("plant").empty());
    CHECK_EQ(only("round_end")["reason"], "eliminated");
}

TEST("record: deathmatch is one round, and a player keeps the number") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto  config                  = MatchSettings::get();
    config.deathmatch.healthPacks = false; // all are killed in one place
    MatchSettings::set(config);
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    shootDown(ann, cid);
    fake::ticks(12 * SECOND); // back, and no longer invincible
    auto& dee = game.defender("Dee");
    MemberManager::setPlayerTeam(dee, TeamEnum::Defender);
    fake::leave(cid);
    fake::ticks(5);
    auto& again = fake::join("Cid");
    fake::ticks(12 * SECOND);
    shootDown(ann, again);
    dee.health = 5; // one magazine is not enough for three
    shootDown(ann, dee);
    CHECK_EQ(only("match")["mode"], "Deathmatch");
    CHECK_EQ(only("match")["rules"], (Line{{"winningScore", 50}, {"matchSeconds", 600}, {"respawnSeconds", 5}, {"healthPacks", false}}));
    CHECK_EQ(only("round")["players"].size(), 2u);
    auto kills = lines("kill");
    CHECK_EQ(kills.size(), 3u);
    if (kills.size() == 3) {
        CHECK_EQ(kills[0]["victim"]["id"], "p2");
        CHECK_EQ(kills[1]["victim"]["id"], "p2");
        CHECK_EQ(kills[2]["victim"]["id"], "p3");
        CHECK(!kills[2].contains("decided"));
    }
    fake::ticks(6 * SECOND);
    fake::leave(again);
    fake::leave(dee);
    fake::ticks(2); // decided, but still the same phase
    CHECK_EQ(phase(), "deathmatch.action");
    fake::hurt(ann, nullptr, 1000);
    CHECK(runUntil("deathmatch.gameover", 20));
    if (auto last = lines("kill"); last.size() == 4) CHECK_EQ(last[3]["decided"], true);
    CHECK_EQ(only("end")["winner"], "Attacker");
    CHECK_EQ(only("end")["attackerScore"], 3);
}

TEST("record: one file per match, also when it is started over or the server stops") {
    for (auto [mode, name] : {std::pair{GameModeEnum::BombPlant, "bombplant"}, std::pair{GameModeEnum::Deathmatch, "deathmatch"}}) {
        std::string prefix = name;
        Game        game;
        game.attacker("Ann");
        game.defender("Cid");
        game.setMode(mode);
        game.start();
        CHECK(runUntil(prefix + ".action", 30 * SECOND));
        game.stop(true);
        fake::ticks(10);
        CHECK_EQ(only("end")["result"], "stopped");
        game.stop(true); // before the first fight: no file
        fake::ticks(10);
        CHECK_EQ(files().size(), 1u);
        CHECK(runUntil(prefix + ".action", 30 * SECOND));
        CHECK_EQ(files().size(), 2u);
        fake::disable();
        int open = 0, shutdown = 0;
        for (auto const& file : files()) {
            auto text = content(file);
            open     += text.find("\"end\"") == std::string::npos;
            shutdown += text.find("\"shutdown\"") != std::string::npos;
        }
        CHECK_EQ(open, 0);
        CHECK_EQ(shutdown, 1);
        fake::enable();
    }
}

TEST("record: a folder that cannot be written costs one warning and nothing else") {
    Game  game;
    std::filesystem::create_directories(fake::dataFolder());
    std::ofstream(fake::dataFolder() / "matches") << "a file";
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    for (int round = 1; round <= 2; ++round) {
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        shootDown(ann, cid);
        CHECK(runUntil("bombplant.roundend", 20));
    }
    CHECK_EQ(score("attacker"), 2);
    CHECK_EQ(fake::logged("W Match record"), 1);
}
