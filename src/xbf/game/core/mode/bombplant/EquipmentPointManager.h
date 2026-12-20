#pragma once

namespace xbf::game {

// modules/core/gamemodes/BombPlant/EquipmentPointManager.ts
namespace EquipmentPointManager {

int getPointLimitForRound(int round);
int getPointLimit(int attackerScore, int defenderScore);

} // namespace EquipmentPointManager

} // namespace xbf::game
