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
#include <set>
#include <string>
#include <utility>

namespace xbf::game::MatchRecorder {

namespace {
using Json = nlohmann::ordered_json;

constexpr int FORMAT = 1; // raise it when a field changes its meaning

struct Record {
    RoomId                             room;
    std::ofstream                      file;
    std::map<std::string, std::string> players; // who it is -> "p1"
    int                                round      = 0;
    std::uint64_t                      roundStart = 0; // tick
    bool                               decided    = false; // the round, or the deathmatch
};

Subs                     gSubs;
std::map<RoomId, Record> gRecords; // of the running matches, from their first fight on
std::set<RoomId>         gTried;   // to open one: once per match, also when that fails

Record* recordOf(RoomId room) {
    auto it = gRecords.find(room);
    return it == gRecords.end() ? nullptr : &it->second;
}

double rounded(double value) { return std::round(value * 100) / 100; }

Json position(Vec3 const& pos) { return Json::array({rounded(pos.x), rounded(pos.y), rounded(pos.z)}); }

// The same number after a reconnect.
std::string const& numberOf(Record& record, Player const& player) {
    auto& number = record.players[xuidOf(player) + "|" + nameOf(player)];
    if (number.empty()) number = "p" + std::to_string(record.players.size());
    return number;
}

Json describe(Record& record, Player const& player) {
    return {{"id", numberOf(record, player)}, {"team", toString(MemberManager::getPlayerTeam(player))}, {"bot", isSimulated(player)}};
}

Json describeAt(Record& record, Player const& player, Vec3 const& place) {
    auto json   = describe(record, player);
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

// false: the file is broken and the record gone.
bool write(Record& record, Json const& line) {
    record.file << line.dump(-1, ' ', false, Json::error_handler_t::replace) << std::endl;
    if (record.file) return true;
    xbf::logger().warn("Match record: could not be written, the rest of the match is missing");
    gRecords.erase(record.room);
    return false;
}

// `type` and when: every line but the first and the last.
Json line(Record const& record, char const* type) {
    double seconds = (double)(scheduler().currentTick() - record.roundStart) / 20;
    return {{"type", type}, {"round", record.round}, {"t", rounded(seconds)}};
}

// Who wins, and when: matches by other rules cannot be compared.
Json rulesOf(Room const& room) {
    if (room.gameMode() == GameModeEnum::Deathmatch) {
        auto const& rules = room.rules().deathmatch;
        return {
            {"winningScore", rules.winningScore},
            {"matchSeconds", rules.matchSeconds},
            {"respawnSeconds", rules.respawnSeconds},
            {"healthPacks", rules.healthPacks},
        };
    }
    auto const& rules = room.rules().bombPlant;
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

void open(Room& room) {
    auto            mode   = toString(room.gameMode());
    auto            folder = dataDir() / "matches";
    auto            name   = localTime("%Y%m%d-%H%M%S-") + std::string(mode);
    std::error_code error;
    std::filesystem::create_directories(folder, error);

    auto path = folder / (name + ".jsonl");
    for (int i = 2; std::filesystem::exists(path, error); ++i) path = folder / (name + "-" + std::to_string(i) + ".jsonl");

    auto& record = gRecords[room.id()];
    record.room  = room.id();
    record.file.open(path, std::ios::binary);
    if (!record.file) {
        xbf::logger().warn("Match record: {} cannot be written, this match is not recorded", path.filename().string());
        gRecords.erase(room.id());
        return;
    }
    xbf::logger().info("Match record: {}", path.filename().string());
    write(
        record,
        {{"type", "match"},
         {"format", FORMAT},
         {"version", modVersion()},
         {"time", localTime("%Y-%m-%dT%H:%M:%S%z")},
         {"mode", mode},
         {"map", room.gameMapId()},
         {"rules", rulesOf(room)}}
    );
}

void close(RoomId room, char const* result, std::optional<TeamEnum> winner, int attackerScore, int defenderScore) {
    gTried.erase(room);
    auto* record = recordOf(room);
    if (!record) return;
    write(
        *record,
        {{"type", "end"},
         {"result", result},
         {"winner", winner ? Json(toString(*winner)) : Json()},
         {"attackerScore", attackerScore},
         {"defenderScore", defenderScore}}
    );
    gRecords.erase(room);
}

void closeEarly(RoomId room, char const* result) {
    auto& variables = Rooms::get(room).variables();
    close(room, result, std::nullopt, (int)variables.number("attacker_score", 0), (int)variables.number("defender_score", 0));
}

void onRoundStarted(RoomId id) {
    auto& room = Rooms::get(id);
    if (gTried.insert(id).second) open(room);
    auto* record = recordOf(id);
    if (!record) return;
    record->round++;
    record->roundStart = scheduler().currentTick();
    record->decided    = false;

    auto round       = line(*record, "round");
    round["players"] = Json::array();
    // Who got a team after the players were placed watches this round, but comes into a deathmatch soon.
    bool deathmatch = room.gameMode() == GameModeEnum::Deathmatch;
    for (auto* player : room.players()) {
        bool plays = deathmatch ? MemberManager::getPlayerTeam(*player) != TeamEnum::Spectator : MemberManager::isFighting(*player);
        if (plays) round["players"].push_back(describe(*record, *player));
    }
    write(*record, round);
}

void onDeath(DeathCountedEvent const& ev) {
    auto& room   = Rooms::of(ev.dead);
    auto* record = recordOf(room.id());
    if (!record) return;
    auto kill        = line(*record, "kill");
    kill["weapon"]   = ev.weapon;
    kill["headshot"] = ev.headshot;
    kill["distance"] = nullptr;
    kill["killer"]   = nullptr;
    if (ev.attacker) {
        kill["killer"] = describeAt(*record, *ev.attacker, location(*ev.attacker));
        if (dimensionOf(*ev.attacker) == dimensionOf(ev.dead))
            kill["distance"] = rounded(xbf::math::distance(location(*ev.attacker), ev.place));
    }
    kill["victim"]         = describeAt(*record, ev.dead, ev.place);
    kill["victim"]["item"] = itemInHand(ev.dead);
    // The fight goes on for a while after the decision. A deathmatch has no event for it.
    bool decided = record->decided
                || (room.gameMode() == GameModeEnum::Deathmatch && DeathmatchState::getWinner(room.variables()) != TeamEnum::Spectator);
    if (decided) kill["decided"] = true;
    write(*record, kill);
}

void onRoundDecided(RoundDecidedEvent const& ev) {
    auto* record = recordOf(ev.room);
    if (!record || record->decided) return; // the explosion of the C4 comes first, then the end of the phase
    record->decided = true;
    auto end         = line(*record, "round_end");
    end["winner"]    = toString(ev.winner);
    end["reason"]    = toString(ev.reason);
    write(*record, end);
}

void writeC4(char const* type, Player& player) {
    auto* record = recordOf(MemberManager::roomOf(player));
    if (!record) return;
    auto event      = line(*record, type);
    event["player"] = describeAt(*record, player, location(player));
    write(*record, event);
}
} // namespace

void init() {
    gSubs.add(gameEvents::roundStarted(), onRoundStarted);
    gSubs.add(gameEvents::deathCounted(), onDeath);
    gSubs.add(gameEvents::c4Planted(), [](Player& player) { writeC4("plant", player); });
    gSubs.add(gameEvents::c4Defused(), [](Player& player) { writeC4("defuse", player); });
    gSubs.add(gameEvents::roundDecided(), onRoundDecided);
    gSubs.add(gameEvents::matchFinished(), [](MatchFinishedEvent const& ev) {
        close(ev.room, "finished", ev.winner, ev.attackerScore, ev.defenderScore);
    });
    gSubs.add(gameEvents::matchStopped(), [](RoomId room) { closeEarly(room, "stopped"); });
}

void shutdown() {
    gSubs.clear();
    for (auto* room : Rooms::all()) closeEarly(room->id(), "shutdown");
    gTried.clear();
}

} // namespace xbf::game::MatchRecorder
