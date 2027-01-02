#include "xbf/game/core/record/MatchRecorder.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Mod.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "nlohmann/json.hpp"

#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace xbf::game::MatchRecorder {

namespace {
using Json = nlohmann::ordered_json;

constexpr int FORMAT = 1; // raise it when a field changes its meaning

struct Record {
    std::ofstream                      file;
    std::map<std::string, std::string> players; // who it is -> "p1"
    int                                round      = 0;
    std::uint64_t                      roundStart = 0; // tick
    bool                               decided    = false; // the round, or the deathmatch
};

Subs                  gSubs;
std::optional<Record> gRecord; // of the running match, from its first fight on
bool                  gTried = false; // to open it: once per match, also when that fails

double rounded(double value) { return std::round(value * 100) / 100; }

Json position(Vec3 const& pos) { return Json::array({rounded(pos.x), rounded(pos.y), rounded(pos.z)}); }

// The same number after a reconnect.
std::string const& numberOf(Player const& player) {
    auto& number = gRecord->players[xuidOf(player) + "|" + nameOf(player)];
    if (number.empty()) number = "p" + std::to_string(gRecord->players.size());
    return number;
}

Json describe(Player const& player) {
    return {{"id", numberOf(player)}, {"team", toString(MemberManager::getPlayerTeam(player))}, {"bot", isSimulated(player)}};
}

Json describeAt(Player const& player, Vec3 const& place) {
    auto json   = describe(player);
    json["pos"] = position(place);
    return json;
}

std::string itemInHand(Player& player) {
    auto const& item = mainhandItem(player);
    if (auto gun = ActorManager::getActor(item)) return gun->config.id;
    return typeOf(item);
}

std::string localTime(char const* format) {
    std::time_t now = std::time(nullptr);
    std::tm     local{};
    localtime_s(&local, &now);
    char text[64];
    return {text, std::strftime(text, sizeof text, format, &local)};
}

void write(Json const& line) {
    if (!gRecord) return;
    gRecord->file << line.dump(-1, ' ', false, Json::error_handler_t::replace) << std::endl;
    if (gRecord->file) return;
    xbf::logger().warn("Match record: could not be written, the rest of the match is missing");
    gRecord.reset();
}

// `type` and when: every line but the first and the last.
Json line(char const* type) {
    double seconds = (double)(scheduler().currentTick() - gRecord->roundStart) / 20;
    return {{"type", type}, {"round", gRecord->round}, {"t", rounded(seconds)}};
}

// Who wins, and when: matches by other rules cannot be compared.
Json rulesOf(GameModeEnum mode) {
    if (mode == GameModeEnum::Deathmatch) {
        auto const& rules = MatchSettings::ofMatch().deathmatch;
        return {
            {"winningScore", rules.winningScore},
            {"matchSeconds", rules.matchSeconds},
            {"respawnSeconds", rules.respawnSeconds},
            {"healthPacks", rules.healthPacks},
        };
    }
    auto const& rules = MatchSettings::ofMatch().bombPlant;
    return {
        {"winningScore", rules.winningScore},
        {"switchSidesAfter", rules.switchSidesAfter()},
        {"overtime", rules.overtime},
        {"overtimeLead", rules.OVERTIME_LEAD},
        {"overtimeMaxScore", rules.overtimeMaxScore()},
        {"firstBuyingSeconds", rules.firstBuyingSeconds},
        {"buyingSeconds", rules.buyingSeconds},
        {"roundSeconds", rules.roundSeconds},
        {"c4Seconds", rules.c4Seconds},
        {"pointLimits", rules.pointLimits}
    };
}

void open() {
    auto            mode   = toString(gameroom().gameMode());
    auto            folder = dataDir() / "matches";
    auto            name   = localTime("%Y%m%d-%H%M%S-") + std::string(mode);
    std::error_code error;
    std::filesystem::create_directories(folder, error);

    auto path = folder / (name + ".jsonl");
    for (int i = 2; std::filesystem::exists(path, error); ++i) path = folder / (name + "-" + std::to_string(i) + ".jsonl");

    gRecord.emplace();
    gRecord->file.open(path, std::ios::binary);
    if (!gRecord->file) {
        xbf::logger().warn("Match record: {} cannot be written, this match is not recorded", path.filename().string());
        gRecord.reset();
        return;
    }
    xbf::logger().info("Match record: {}", path.filename().string());
    write(
        {{"type", "match"},
         {"format", FORMAT},
         {"version", modVersion()},
         {"time", localTime("%Y-%m-%dT%H:%M:%S%z")},
         {"mode", mode},
         {"map", gameroom().gameMapId()},
         {"rules", rulesOf(gameroom().gameMode())}}
    );
}

void close(char const* result, std::optional<TeamEnum> winner, int attackerScore, int defenderScore) {
    gTried = false;
    if (!gRecord) return;
    write(
        {{"type", "end"},
         {"result", result},
         {"winner", winner ? Json(toString(*winner)) : Json()},
         {"attackerScore", attackerScore},
         {"defenderScore", defenderScore}}
    );
    gRecord.reset();
}

void closeEarly(char const* result) {
    close(result, std::nullopt, (int)gameroom().variables().number("attacker_score", 0), (int)gameroom().variables().number("defender_score", 0));
}

void onRoundStarted() {
    if (!std::exchange(gTried, true)) open();
    if (!gRecord) return;
    gRecord->round++;
    gRecord->roundStart = scheduler().currentTick();
    gRecord->decided    = false;

    auto round       = line("round");
    round["players"] = Json::array();
    // Who got a team after the players were placed watches this round, but comes into a deathmatch soon.
    bool deathmatch = gameroom().gameMode() == GameModeEnum::Deathmatch;
    for (auto* player : MemberManager::getPlayers()) {
        bool plays = deathmatch ? MemberManager::getPlayerTeam(*player) != TeamEnum::Spectator : MemberManager::isFighting(*player);
        if (plays) round["players"].push_back(describe(*player));
    }
    write(round);
}

void onDeath(DeathCountedEvent const& ev) {
    if (!gRecord) return;
    auto kill        = line("kill");
    kill["weapon"]   = ev.weapon;
    kill["headshot"] = ev.headshot;
    kill["distance"] = nullptr;
    kill["killer"]   = nullptr;
    if (ev.attacker) {
        kill["killer"] = describeAt(*ev.attacker, location(*ev.attacker));
        if (dimensionOf(*ev.attacker) == dimensionOf(ev.dead))
            kill["distance"] = rounded(xbf::math::distance(location(*ev.attacker), ev.place));
    }
    kill["victim"]         = describeAt(ev.dead, ev.place);
    kill["victim"]["item"] = itemInHand(ev.dead);
    // The fight goes on for a while after the decision. A deathmatch has no event for it.
    bool decided = gRecord->decided
                || (gameroom().gameMode() == GameModeEnum::Deathmatch && DeathmatchState::getWinner(gameroom().variables()) != TeamEnum::Spectator);
    if (decided) kill["decided"] = true;
    write(kill);
}

void onRoundDecided(RoundDecidedEvent const& ev) {
    if (!gRecord || gRecord->decided) return; // the explosion of the C4 comes first, then the end of the phase
    gRecord->decided = true;
    auto end         = line("round_end");
    end["winner"]    = toString(ev.winner);
    end["reason"]    = toString(ev.reason);
    write(end);
}

void writeC4(char const* type, Player& player) {
    if (!gRecord) return;
    auto event      = line(type);
    event["player"] = describeAt(player, location(player));
    write(event);
}
} // namespace

void init() {
    gSubs.add(gameEvents::roundStarted(), [](RoomId) { onRoundStarted(); });
    gSubs.add(gameEvents::deathCounted(), onDeath);
    gSubs.add(gameEvents::c4Planted(), [](Player& player) { writeC4("plant", player); });
    gSubs.add(gameEvents::c4Defused(), [](Player& player) { writeC4("defuse", player); });
    gSubs.add(gameEvents::roundDecided(), onRoundDecided);
    gSubs.add(gameEvents::matchFinished(), [](MatchFinishedEvent const& ev) {
        close("finished", ev.winner, ev.attackerScore, ev.defenderScore);
    });
    gSubs.add(gameEvents::matchStopped(), [](RoomId) { closeEarly("stopped"); });
}

void shutdown() {
    gSubs.clear();
    closeEarly("shutdown");
}

} // namespace xbf::game::MatchRecorder
