#pragma once

#include "xbf/game/settings/MatchSettings.h"

namespace xbf::game {

namespace EquipmentPointManager {

int getPointLimit(MatchSettings::BombPlantRules const& rules, int attackerScore, int defenderScore);

} // namespace EquipmentPointManager

} // namespace xbf::game
