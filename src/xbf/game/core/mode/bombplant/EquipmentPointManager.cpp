#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"

#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"

#include <algorithm>
#include <array>

namespace xbf::game::EquipmentPointManager {

namespace {
// Rounds 1-4 of each half; the deciding round (4:4) gets the full limit.
constexpr std::array<int, BombPlantConfig::SWITCH_SIDE_ROUNDS> POINT_LIMITS{6, 8, 10, 12};
constexpr int DECIDER_POINT_LIMIT = 16;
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
