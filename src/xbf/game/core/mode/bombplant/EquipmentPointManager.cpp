#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"

#include <algorithm>
#include <array>

namespace xbf::game::EquipmentPointManager {

namespace {
constexpr std::array<int, 7> POINT_LIMITS{6, 8, 10, 12, 14, 16, 16};
}

int getPointLimitForRound(int round) {
    int safeRound = std::max(1, round);
    return POINT_LIMITS[std::min<int>(safeRound, (int)POINT_LIMITS.size()) - 1];
}

// Quirk kept: (a + d) % 7 maps round 7, 14, ... to 0 -> clamped to 1 -> the lowest limit (6).
int getPointLimit(int attackerScore, int defenderScore) {
    return getPointLimitForRound((attackerScore + defenderScore) % (int)POINT_LIMITS.size());
}

} // namespace xbf::game::EquipmentPointManager
