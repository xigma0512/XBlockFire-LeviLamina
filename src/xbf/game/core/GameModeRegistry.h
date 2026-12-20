#pragma once

#include "xbf/game/core/IGameMode.h"

#include <memory>

namespace xbf::game {

// modules/core/gamemodes/GameModeRegistry.ts
// Game modes register themselves from their module init() (called from Game.cpp init()):
//   GameModeRegistry::registerMode(std::make_shared<BombPlantMode>());
// getMode() falls back to BombPlant; if nothing is registered at all a built-in null mode is returned
// (createIdlePhase() == nullptr, no tasks) so the game does nothing instead of crashing.
namespace GameModeRegistry {

void registerMode(std::shared_ptr<IGameMode> mode);
std::shared_ptr<IGameMode> getMode(GameModeEnum modeId);
void clear();

} // namespace GameModeRegistry

} // namespace xbf::game
