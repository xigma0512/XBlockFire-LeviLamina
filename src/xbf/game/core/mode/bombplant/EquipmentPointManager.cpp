#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"

#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"

#include <algorithm>

namespace xbf::game::EquipmentPointManager {

// The default limits (BombPlantRules::pointLimits) of rounds 1-4 of each half are tuned against ShopCatalog.cpp prices (near / light sniper 11-12, rifle 14, M249 17, AWP 24,
// heavy armor 11, light armor 4, throwables 2-5, four of them 11-14):
//   1: pistol round, the cheapest primary costs 11, heavy armor 11; two or three throwables, never four
//   2: a rifle with light armor or a few throwables, or a cheaper primary with three throwables; no heavy armor
//   3: rifle + heavy armor + 8 points of throwables; the AWP leaves 9 points (light armor and one or two throwables)
//   4: M249 + heavy armor + 12 points of throwables, or AWP + heavy armor + 5 points of throwables
// Every round of the overtime gets the last limit.
int getPointLimit(int attackerScore, int defenderScore) {
    auto const& limits = BombPlantConfig::rules().pointLimits;
    if (MatchRules::isOvertime(attackerScore, defenderScore)) return limits.back();
    return limits[std::min<std::size_t>(MatchRules::roundOfHalf(attackerScore, defenderScore), limits.size()) - 1];
}

} // namespace xbf::game::EquipmentPointManager
