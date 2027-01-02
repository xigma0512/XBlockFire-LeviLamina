#pragma once

#include <string>
#include <vector>

namespace xbf::game::MatchSettings {

struct Range {
    int min, max;
};

// The defaults are the rules the game was made for. Limits: correct().
struct BombPlantRules {
    int  winningScore       = 5;
    bool overtime           = true; // from one round before the victory of both teams on; false = that round decides
    int  firstBuyingSeconds = 20;   // the first round of the match, of the second half and of the overtime
    int  buyingSeconds      = 10;
    int  roundSeconds       = 120;
    int  c4Seconds          = 50;
    // Rounds 1, 2, ... of each half. The last one goes on for the rest of the half, and is that of the overtime.
    std::vector<int> pointLimits = {8, 20, 33, 35};

    // Rounds. Nobody can have won before both sides were played.
    [[nodiscard]] int switchSidesAfter() const { return winningScore - 1; }
    // This many points ahead win the overtime, or this score.
    static constexpr int OVERTIME_LEAD = 2;
    [[nodiscard]] int    overtimeMaxScore() const { return winningScore + 5; }

    static constexpr Range WINNING_SCORE{2, 30}, BUYING{5, 120}, ROUND{30, 600}, C4{15, 120}, POINTS{0, 60};
};

struct DeathmatchRules {
    int  winningScore      = 50;
    int  matchSeconds      = 600;
    int  respawnSeconds    = 5;
    bool healthPacks       = true; // the kill of an enemy leaves one
    int  healthPackSeconds = 15;

    static constexpr Range WINNING_SCORE{1, 99}, MATCH{60, 3600}, RESPAWN{1, 30}; // two digits: the top bar has no more
    static constexpr Range HEALTH_PACK{5, 60};
};

// Several rooms, the small lobby and what runs the rooms by itself.
struct RoomRules {
    // Who comes onto the server is in no room, but in the small lobby, and chooses one. false = everybody in room 1.
    bool lobby = true;
    // For each mode one room that can be joined is kept open (needs the map copies of tools/world/copy_rooms.py).
    bool autoRooms = true;
    // In a running match test bots fill both teams up to teamSize; only people count for the start.
    bool autoBots    = true;
    int  teamSize    = 5;
    int  maxPlayers  = 10; // people who play in one room; spectators do not count
    int  minPlayers  = 6;  // the long countdown runs from this many on
    int  waitSeconds = 180;
    int  voteSeconds = 15; // for the next map, after a match; 0 = the rotation
    int  rejoinSeconds = 120; // how long the place of who disconnects is kept; 0 = not at all
    bool adminOnlyXray = true; // only admins see through walls while spectating
    // A team chosen during a match counts from the player's next life; false = only from the next match.
    bool midMatchSwitch = true;
    int  teamBalance    = 2; // people a team may have more than the other, by the players' own choice; 0 = no limit

    static constexpr Range TEAM_SIZE{1, 10}, MAX_PLAYERS{2, 20}, MIN_PLAYERS{1, 20}, WAIT{10, 900}, VOTE{0, 60},
        REJOIN{0, 900}, BALANCE{0, 20};
};

// config/match.json
struct Config {
    int version = 1;
    // The countdown in the lobby runs while there are this many players: everybody but those who chose to spectate.
    bool autoStart        = true; // false = only an admin starts a match
    int  autoStartPlayers = 10;
    int  autoStartSeconds = 20;
    // Map ids: after every match the next one, over and over. Empty = the map stays.
    std::vector<int> mapRotation = {0, 2, 3, 4, 5};
    // How strongly players who overlap push each other apart. 0.1 = Java Edition (0.05, from each of the two),
    // 0 = not at all.
    float           playerPush = 0.1f;
    BombPlantRules  bombPlant;
    DeathmatchRules deathmatch;
    RoomRules       rooms;

    static constexpr Range AUTO_START_PLAYERS{2, 20}, AUTO_START_SECONDS{5, 120};
};

// A value that could not stay as it was: too small, too large, or against another one.
struct Correction {
    std::string field; // as in the file, e.g. "bombPlant.roundSeconds"
    int         from, to;
};
std::vector<Correction> correct(Config& config);

void load();
// What is set now.
Config const& get();

// Corrects the new settings, uses them from now on and writes them to the file.
struct Change {
    std::vector<Correction> corrections;
    bool                    written; // false = lost with the next start of the server
};
Change set(Config config);

} // namespace xbf::game::MatchSettings
