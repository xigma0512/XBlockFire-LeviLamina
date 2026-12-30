// The lobby: when a match starts by itself, and what the players read meanwhile.

#include "GameTest.h"

#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"

#include <vector>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

void setAutoStart(int players) {
    fake::setConfig<MatchSettings::Config>("match.json", [=](auto& config) { config.autoStartPlayers = players; });
}

// The plugin reads its configs when it is enabled.
void reload() {
    fake::disable();
    fake::ticks();
    fake::enable();
    fake::ticks(10);
}

bool reads(fake::Actor const& player, std::string const& text) { return player.subtitle.find(text) != std::string::npos; }

} // namespace

TEST("auto-start: both modes, with the number of players from match.json") {
    for (auto [mode, name] : {std::pair{GameModeEnum::BombPlant, "bombplant"}, std::pair{GameModeEnum::Deathmatch, "deathmatch"}}) {
        Game game;
        setAutoStart(2);
        reload();
        game.setMode(mode);
        fake::join("Ann");
        fake::ticks(25 * 20);
        CHECK(PhaseManager::inLobby());
        fake::join("Bob");
        fake::ticks(25 * 20);
        CHECK(phase().starts_with(name));
        CHECK(!PhaseManager::inLobby());
    }
}

TEST("auto-start: ten players without a setting") {
    Game game;
    for (int i = 1; i <= 9; ++i) fake::join("P" + std::to_string(i));
    fake::ticks(25 * 20);
    CHECK(PhaseManager::inLobby());
    auto& last = fake::join("P10");
    TeamSelection::apply(last, TeamEnum::Spectator, false);
    fake::ticks(25 * 20);
    CHECK(PhaseManager::inLobby());
    CHECK(reads(last, "§e9§7 / 10"));
    TeamSelection::apply(last, std::nullopt, false);
    fake::ticks(5);
    CHECK(reads(last, "即將開始"));
    fake::ticks(25 * 20);
    CHECK(!PhaseManager::inLobby());
}

TEST("auto-start: not without players, humans or a second team, and the players read why") {
    Game game;
    setAutoStart(2);
    reload();
    fake::ticks(25 * 20);
    CHECK(PhaseManager::inLobby());

    BotManager::add(TeamEnum::Attacker);
    BotManager::add(TeamEnum::Defender);
    auto& ann = fake::join("Ann");
    TeamSelection::apply(ann, TeamEnum::Spectator, false);
    fake::ticks(25 * 20);
    CHECK(PhaseManager::inLobby());
    CHECK(reads(ann, "需要真人"));
    BotManager::removeAll();
    fake::ticks(5);
    CHECK(reads(ann, "§e0§7 / 2"));

    auto& bob = fake::join("Bob");
    TeamSelection::apply(ann, TeamEnum::Attacker, false);
    fake::ticks(5);
    CHECK(reads(ann, "即將開始"));
    TeamSelection::apply(bob, TeamEnum::Attacker, false);
    fake::ticks(25 * 20);
    CHECK(PhaseManager::inLobby());
    CHECK(reads(ann, "兩隊都需要有人"));
    fake::leave(bob);
    fake::ticks(5);
    CHECK(reads(ann, "§e1§7 / 2"));

    // a bot is enough for the other team
    BotManager::add(TeamEnum::Defender);
    fake::ticks(25 * 20);
    CHECK(!PhaseManager::inLobby());
}

TEST("match.json: limits, and the defaults again when the setting is gone") {
    Game game;
    for (auto [set, used] : {std::pair{99, 20}, std::pair{0, 2}, std::pair{7, 7}}) {
        setAutoStart(set);
        reload();
        CHECK_EQ(MatchSettings::get().autoStartPlayers, used);
        CHECK(fake::logged("with " + std::to_string(used) + " players") > 0);
    }
    fake::world().configs.clear();
    reload();
    CHECK_EQ(MatchSettings::get().autoStartPlayers, 10);
}

TEST("the lobby menu lists who is in which team, also without a choice") {
    using Texts = std::vector<std::string>;
    Game  game;
    auto  shown = [] { return TeamLists::buttons(TeamLists::collect(), "Bob"); };
    CHECK((shown() == Texts{"xtAH:§6進攻方 0", "xtDH:§b防守方 0", "xtUH:§f自動分配 0", "xtSH:§7觀戰 0"}));

    auto& bob = fake::join("Bob");
    TeamSelection::apply(fake::join("Dee"), TeamEnum::Spectator, false);
    TeamSelection::apply(fake::join("Cid"), TeamEnum::Attacker, false);
    TeamSelection::apply(bob, TeamEnum::Attacker, false);
    TeamSelection::apply(fake::join("Eve"), TeamEnum::Defender, false);
    fake::join("Ann");
    CHECK((shown() == Texts{
        "xtAH:§6進攻方 2", "xtAN:§eBob\n§fCid", "xtDH:§b防守方 1", "xtDN:§fEve", "xtUH:§f自動分配 1", "xtUN:§fAnn", "xtSH:§7觀戰 1", "xtSN:§7Dee"
    }));
    TeamSelection::apply(bob, std::nullopt, false);
    BotManager::add(TeamEnum::Defender);
    auto texts = shown();
    CHECK_EQ(texts[1], "xtAN:§fCid");
    CHECK_EQ(texts[2], "xtDH:§b防守方 2");
    CHECK_EQ(texts[5], "xtUN:§fAnn\n§eBob");
}

TEST("the lobby menu is closed when the match starts, and other rounds do not close anything") {
    for (auto [mode, first] : {std::pair{GameModeEnum::BombPlant, "bombplant.buying"}, std::pair{GameModeEnum::Deathmatch, "deathmatch.pre_start"}}) {
        Game  game;
        auto& ann = game.attacker("Ann");
        auto& cid = game.defender("Cid");
        auto& dee = fake::join("Dee");
        TeamSelection::apply(dee, TeamEnum::Spectator, false);
        game.setMode(mode);
        for (auto* player : {&ann, &cid, &dee}) player->formsClosed = 0;
        game.start();
        CHECK(runUntil(first, 20));
        for (auto* player : {&ann, &cid, &dee}) CHECK(player->formsClosed > 0);
        if (mode != GameModeEnum::BombPlant) continue;

        CHECK(runUntil("bombplant.action", 30 * SECOND));
        shootDown(ann, cid);
        CHECK(runUntil("bombplant.roundend", 20));
        for (auto* player : {&ann, &cid, &dee}) player->formsClosed = 0;
        CHECK(runUntil("bombplant.buying", 10 * SECOND));
        for (auto* player : {&ann, &cid, &dee}) CHECK_EQ(player->formsClosed, 0);
    }
}

TEST("the world: no death screen, no random ticks, and nobody can sprint in a match") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    CHECK(fake::world().immediateRespawn);
    // the maps stay as they were built
    CHECK_EQ(fake::world().gameRules["randomtickspeed"], "0");
    CHECK_EQ(fake::world().gameRules["projectilescanbreakblocks"], "false");
    ann.food = 3;
    fake::ticks(1 * SECOND);
    CHECK_EQ(ann.food, 20.0f);
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(ann.food, 6.0f); // sprinting needs more
    ann.food = 20;
    fake::ticks(1 * SECOND);
    CHECK_EQ(ann.food, 6.0f);
    game.stop(false);
    fake::ticks(2 * SECOND);
    CHECK_EQ(ann.food, 20.0f);
}

TEST("the plugin is disabled before the fight has begun: everybody can walk again") {
    for (auto [mode, first] : {std::pair{GameModeEnum::BombPlant, "bombplant.buying"}, std::pair{GameModeEnum::Deathmatch, "deathmatch.pre_start"}}) {
        Game  game;
        auto& ann = game.attacker("Ann");
        game.defender("Cid");
        game.setMode(mode);
        game.start();
        CHECK(runUntil(first, 20));
        CHECK(!ann.permissions["lateral_movement"]);
        fake::disable();
        CHECK(ann.permissions["lateral_movement"]);
    }
}

TEST("no name above anybody's head, in the lobby too; the real one is back at leaving and when the plugin stops") {
    Game  game;
    auto& ann = fake::join("Ann");
    auto& cid = beginToJoin("Cid"); // the client is still loading
    auto& bot = fake::of(*spawnSimulatedPlayer("Bot1", fake::world().spawn));
    fake::ticks(1);
    for (auto* player : {&ann, &cid, &bot}) CHECK_EQ(player->nameTag, std::string());
    CHECK_EQ(nameOf(ann), std::string("Ann"));

    ann.nameTag = "Ann"; // whatever puts it back
    fake::ticks(1);
    CHECK_EQ(ann.nameTag, std::string());

    fake::leave(bot);
    CHECK_EQ(bot.nameTag, std::string("Bot1"));
    fake::disable();
    CHECK_EQ(ann.nameTag, std::string("Ann"));
    CHECK_EQ(cid.nameTag, std::string("Cid"));
}
