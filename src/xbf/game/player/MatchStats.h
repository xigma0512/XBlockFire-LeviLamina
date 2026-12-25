#pragma once

#include "xbf/api/Server.h"

#include <string>

namespace xbf::game::MatchStats {

// Per-player statistics of the current match, kept by name like the "<name>.kills" / "<name>.deaths" variables
// (which stay the source for kills and deaths), so a player who reconnects keeps them.
struct Record {
    int    kills     = 0;
    int    deaths    = 0;
    int    assists   = 0;
    int    headshots = 0; // kills whose last hit was a head shot
    int    plants    = 0;
    int    defuses   = 0;
    double damage    = 0; // health really taken from enemies
};

void reset();      // a new match starts
void freeze();     // the match is decided: nothing counts any more until reset()
void startRound(); // everybody is healed: earlier damage no longer earns an assist
void startLife(Player& player); // the same for one player

// Call before the victim's health changes: the damage counted never exceeds the health left. Enemies only.
void addDamage(Player& attacker, Player& victim, double damage);
// Counts the death and the kill. `killer` is the enemy credited with it, or null (suicide, team kill, no attacker).
void onDeath(Player& dead, Player* killer, bool headshot);
void addPlant(Player& player);
void addDefuse(Player& player);

Record get(std::string const& playerName);

} // namespace xbf::game::MatchStats
