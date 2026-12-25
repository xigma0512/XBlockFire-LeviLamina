// The lobby: when a match starts by itself, and what the players read meanwhile.

#include "GameTest.h"

#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/MatchSettings.h"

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
    CHECK(reads(last, "(9/10)"));
    TeamSelection::apply(last, std::nullopt, false);
    fake::ticks(5);
    CHECK(reads(last, "秒後開始"));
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
    CHECK(reads(ann, "(0/2)"));

    auto& bob = fake::join("Bob");
    TeamSelection::apply(ann, TeamEnum::Attacker, false);
    fake::ticks(5);
    CHECK(reads(ann, "秒後開始"));
    TeamSelection::apply(bob, TeamEnum::Attacker, false);
    fake::ticks(25 * 20);
    CHECK(PhaseManager::inLobby());
    CHECK(reads(ann, "兩隊都需要有人"));
    fake::leave(bob);
    fake::ticks(5);
    CHECK(reads(ann, "(1/2)"));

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
