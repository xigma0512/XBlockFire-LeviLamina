#include "xbf/game/player/MatchStats.h"

#include "xbf/api/Actors.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <map>

namespace xbf::game {

namespace {
constexpr double kAssistShare = 0.4; // of the victim's full health
} // namespace

void StatsBook::increment(std::string const& variable) { mVariables.set(variable, mVariables.number(variable, 0) + 1); }

void StatsBook::reset() {
    mRecords.clear();
    mDamageTaken.clear();
    mFrozen = false;
}

void StatsBook::freeze() { mFrozen = true; }

void StatsBook::startRound() { mDamageTaken.clear(); }

void StatsBook::startLife(Player& player) { mDamageTaken.erase(nameOf(player)); }

void StatsBook::addDamage(Player& attacker, Player& victim, double damage) {
    if (mFrozen) return;
    if (MemberManager::getPlayerTeam(attacker) == MemberManager::getPlayerTeam(victim)) return;
    double taken = std::min(damage, (double)currentHealth(victim));
    if (taken <= 0) return;
    mRecords[nameOf(attacker)].damage             += taken;
    mDamageTaken[nameOf(victim)][nameOf(attacker)] += taken;
}

void StatsBook::onDeath(Player& dead, Player* killer, bool headshot) {
    if (mFrozen) return;
    auto taken = mDamageTaken.extract(nameOf(dead));
    increment(nameOf(dead) + ".deaths");
    if (!killer) return;

    std::string killerName = nameOf(*killer);
    increment(killerName + ".kills");
    if (headshot) mRecords[killerName].headshots++;
    if (taken.empty()) return;
    for (auto const& [name, damage] : taken.mapped()) {
        if (name != killerName && damage >= kAssistShare * maxHealth(dead)) mRecords[name].assists++;
    }
}

void StatsBook::addPlant(Player& player) { mRecords[nameOf(player)].plants++; }
void StatsBook::addDefuse(Player& player) { mRecords[nameOf(player)].defuses++; }

MatchStats::Record StatsBook::get(std::string const& playerName) const {
    MatchStats::Record record;
    if (auto it = mRecords.find(playerName); it != mRecords.end()) record = it->second;
    record.kills  = (int)mVariables.number(playerName + ".kills", 0);
    record.deaths = (int)mVariables.number(playerName + ".deaths", 0);
    return record;
}

} // namespace xbf::game
