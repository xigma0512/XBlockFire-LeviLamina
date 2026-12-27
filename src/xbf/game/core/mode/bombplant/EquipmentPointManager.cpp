#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"

#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"

#include <algorithm>

namespace xbf::game::EquipmentPointManager {

// The default limits (BombPlantRules::pointLimits) of rounds 1-4 of each half are tuned against ShopCatalog.cpp prices
// (UMP45 9, SG200 10, P90 11, SSG 08 12, rifle 14, M249 17, AWP 24, heavy armor 11, light armor 4, throwables 2-5, four of
// them 11-14):
//   1: pistol round, the cheapest primary costs 9 and heavy armor 11; the Deagle (5) leaves no points for light armor
//   2: a rifle with light armor and a flashbang, or the UMP45 with heavy armor and nothing else; heavy armor with no other
//   3: rifle + heavy armor + 8 points of throwables, near gun + heavy armor + 11-13; the AWP leaves 9 points
//   4: rifle + heavy armor + 10 points of throwables, near gun + heavy armor + 13-15, M249 + heavy armor + 7, or AWP +
//      heavy armor and nothing else
// Every round of the overtime gets the last limit.
int getPointLimit(int attackerScore, int defenderScore) {
    auto const& limits = BombPlantConfig::rules().pointLimits;
    if (MatchRules::isOvertime(attackerScore, defenderScore)) return limits.back();
    return limits[std::min<std::size_t>(MatchRules::roundOfHalf(attackerScore, defenderScore), limits.size()) - 1];
}

} // namespace xbf::game::EquipmentPointManager
