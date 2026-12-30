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

// The rules of a running match do not change: they are those of get() from the moment it began.
void          beginMatch();
Config const& ofMatch();

} // namespace xbf::game::MatchSettings
