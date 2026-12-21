#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"

#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

#include <algorithm>
#include <array>

namespace xbf::game::EquipmentPointManager {

namespace {
// Rounds 1-4 of each half, tuned against ShopCatalog.cpp prices (P90 / SG200 13, rifle 14, AWP 24, heavy armor 8, all throwables 8):
//   1: pistol round, the cheapest primary costs 13
//   2: a primary, but not with heavy armor or every throwable on top
//   3: rifle + heavy armor + every throwable; the AWP leaves 6 points (light armor or a few throwables)
//   4: everything, AWP included
// The deciding round (4:4) also gets the full limit.
constexpr std::array<int, BombPlantConfig::SWITCH_SIDE_ROUNDS> POINT_LIMITS{10, 20, 30, 40};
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
