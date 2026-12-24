#include "xbf/game/player/MatchStats.h"

#include "xbf/api/Actors.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Variable.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <map>

namespace xbf::game::MatchStats {

namespace {
constexpr double kAssistShare = 0.4; // of the victim's full health

std::map<std::string, Record>                        gRecords;
std::map<std::string, std::map<std::string, double>> gDamageTaken; // victim -> enemy -> damage in this life
bool                                                 gFrozen = false;

void increment(std::string const& variable) { setVariable(variable, variableNumber(variable, 0) + 1); }
} // namespace

void reset() {
    gRecords.clear();
    gDamageTaken.clear();
    gFrozen = false;
}

void freeze() { gFrozen = true; }

void startRound() { gDamageTaken.clear(); }

void startLife(Player& player) { gDamageTaken.erase(nameOf(player)); }

void addDamage(Player& attacker, Player& victim, double damage) {
    if (gFrozen) return;
    if (MemberManager::getPlayerTeam(attacker) == MemberManager::getPlayerTeam(victim)) return;
    double taken = std::min(damage, (double)currentHealth(victim));
    if (taken <= 0) return;
    gRecords[nameOf(attacker)].damage              += taken;
    gDamageTaken[nameOf(victim)][nameOf(attacker)] += taken;
}

void onDeath(Player& dead, Player* killer, bool headshot) {
    if (gFrozen) return;
    auto taken = gDamageTaken.extract(nameOf(dead));
    increment(nameOf(dead) + ".deaths");
    if (!killer) return;

    std::string killerName = nameOf(*killer);
    increment(killerName + ".kills");
    if (headshot) gRecords[killerName].headshots++;
    if (taken.empty()) return;
    for (auto const& [name, damage] : taken.mapped()) {
        if (name != killerName && damage >= kAssistShare * maxHealth(dead)) gRecords[name].assists++;
    }
}

void addPlant(Player& player) { gRecords[nameOf(player)].plants++; }
void addDefuse(Player& player) { gRecords[nameOf(player)].defuses++; }

Record get(std::string const& playerName) {
    Record record;
    if (auto it = gRecords.find(playerName); it != gRecords.end()) record = it->second;
    record.kills  = (int)variableNumber(playerName + ".kills", 0);
    record.deaths = (int)variableNumber(playerName + ".deaths", 0);
    return record;
}

} // namespace xbf::game::MatchStats
