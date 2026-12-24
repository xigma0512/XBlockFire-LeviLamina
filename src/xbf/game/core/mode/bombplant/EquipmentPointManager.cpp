#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"

#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

#include <algorithm>
#include <array>

namespace xbf::game::EquipmentPointManager {

namespace {
// Rounds 1-4 of each half, tuned against ShopCatalog.cpp prices (near / light sniper 11-12, rifle 14, M249 17, AWP 24,
// heavy armor 11, light armor 4, throwables 2-5, four of them 11-14):
//   1: pistol round, the cheapest primary costs 11, heavy armor 11; two or three throwables, never four
//   2: a rifle with light armor or a few throwables, or a cheaper primary with three throwables; no heavy armor
//   3: rifle + heavy armor + 8 points of throwables; the AWP leaves 9 points (light armor and one or two throwables)
//   4: M249 + heavy armor + 12 points of throwables, or AWP + heavy armor + 5 points of throwables
// The deciding round (4:4) also gets the full limit.
constexpr std::array<int, BombPlantConfig::SWITCH_SIDE_ROUNDS> POINT_LIMITS{10, 20, 33, 40};
constexpr int DECIDER_POINT_LIMIT = POINT_LIMITS.back();
}

int getPointLimitForRound(int round) {
    int safeRound = std::max(1, round);
    return POINT_LIMITS[std::min<int>(safeRound, (int)POINT_LIMITS.size()) - 1];
}

int getPointLimit(int attackerScore, int defenderScore) {
    constexpr int kLast = BombPlantConfig::WINNING_SCORE - 1;
    if (attackerScore == kLast && defenderScore == kLast) return DECIDER_POINT_LIMIT;
    return getPointLimitForRound((attackerScore + defenderScore) % BombPlantConfig::SWITCH_SIDE_ROUNDS + 1);
}

} // namespace xbf::game::EquipmentPointManager
