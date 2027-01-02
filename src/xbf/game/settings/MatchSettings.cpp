#include "xbf/game/settings/MatchSettings.h"

#include "xbf/api/ConfigFile.h"
#include "xbf/api/Server.h"
#include "xbf/game/settings/GameMaps.h"

#include <algorithm>
#include <utility>

namespace xbf::game::MatchSettings {

namespace {
constexpr char const* FILE_NAME  = "match.json";
constexpr std::size_t MAX_LIMITS = BombPlantRules::WINNING_SCORE.max; // longer than any half

Config gConfig;

// Every map once: from one that comes twice, the way would always go on from the first place.
void checkRotation(Config& config) {
    for (int id : std::exchange(config.mapRotation, {})) {
        if (!gameMaps().contains(id)) xbf::logger().warn("match.json: mapRotation: there is no map {}", id);
        else if (std::ranges::contains(config.mapRotation, id)) xbf::logger().warn("match.json: mapRotation: map {} is in the list twice", id);
        else config.mapRotation.push_back(id);
    }
}
} // namespace

std::vector<Correction> correct(Config& config) {
    std::vector<Correction> corrections;
    auto limit = [&](std::string const& field, int& value, Range range) {
        int used = std::clamp(value, range.min, range.max);
        if (used != value) corrections.push_back({field, value, used});
        value = used;
    };
    limit("autoStartPlayers", config.autoStartPlayers, Config::AUTO_START_PLAYERS);
    limit("autoStartSeconds", config.autoStartSeconds, Config::AUTO_START_SECONDS);
    config.playerPush = std::clamp(config.playerPush, 0.0f, 0.5f);
    checkRotation(config);

    auto& bomb = config.bombPlant;
    limit("bombPlant.winningScore", bomb.winningScore, BombPlantRules::WINNING_SCORE);
    limit("bombPlant.firstBuyingSeconds", bomb.firstBuyingSeconds, BombPlantRules::BUYING);
    limit("bombPlant.buyingSeconds", bomb.buyingSeconds, BombPlantRules::BUYING);
    limit("bombPlant.roundSeconds", bomb.roundSeconds, BombPlantRules::ROUND);
    limit("bombPlant.c4Seconds", bomb.c4Seconds, BombPlantRules::C4);
    if (bomb.pointLimits.empty()) bomb.pointLimits = BombPlantRules{}.pointLimits;
    if (bomb.pointLimits.size() > MAX_LIMITS) bomb.pointLimits.resize(MAX_LIMITS);
    for (int& points : bomb.pointLimits) limit("bombPlant.pointLimits", points, BombPlantRules::POINTS);

    auto& deathmatch = config.deathmatch;
    limit("deathmatch.winningScore", deathmatch.winningScore, DeathmatchRules::WINNING_SCORE);
    limit("deathmatch.matchSeconds", deathmatch.matchSeconds, DeathmatchRules::MATCH);
    limit("deathmatch.respawnSeconds", deathmatch.respawnSeconds, DeathmatchRules::RESPAWN);
    limit("deathmatch.healthPackSeconds", deathmatch.healthPackSeconds, DeathmatchRules::HEALTH_PACK);

    auto& rooms = config.rooms;
    limit("rooms.teamSize", rooms.teamSize, RoomRules::TEAM_SIZE);
    limit("rooms.maxPlayers", rooms.maxPlayers, RoomRules::MAX_PLAYERS);
    limit("rooms.minPlayers", rooms.minPlayers, RoomRules::MIN_PLAYERS);
    limit("rooms.waitSeconds", rooms.waitSeconds, RoomRules::WAIT);
    limit("rooms.voteSeconds", rooms.voteSeconds, RoomRules::VOTE);
    limit("rooms.rejoinSeconds", rooms.rejoinSeconds, RoomRules::REJOIN);
    limit("rooms.teamBalance", rooms.teamBalance, RoomRules::BALANCE);
    return corrections;
}

void load() {
    loadConfigFile(gConfig, FILE_NAME);
    for (auto const& [field, from, to] : correct(gConfig)) xbf::logger().warn("match.json: {}: {} is not possible, using {}", field, from, to);
    xbf::logger().info(
        "Match: starts {} with {} players, map rotation [{}], player push {}", gConfig.autoStart ? "by itself" : "only by an admin, not",
        gConfig.autoStartPlayers, fmt::join(gConfig.mapRotation, ", "), gConfig.playerPush
    );
    auto const& rooms = gConfig.rooms;
    xbf::logger().info("Rooms: small lobby {}, opened by themselves {}, filled with bots {}", rooms.lobby, rooms.autoRooms, rooms.autoBots);
    if (rooms.autoRooms)
        xbf::logger().info("Rooms 2 to 5 need their own copies of the maps in the world (tools/world/copy_rooms.py)");
}

Config const& get() { return gConfig; }

Change set(Config config) {
    auto corrections = correct(config);
    gConfig          = std::move(config);
    return {std::move(corrections), saveConfigFile(gConfig, FILE_NAME)};
}

} // namespace xbf::game::MatchSettings
