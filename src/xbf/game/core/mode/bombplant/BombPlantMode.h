#pragma once

#include "xbf/game/core/IGameMode.h"

namespace xbf::game {

// modules/core/gamemodes/BombPlant/BombPlantMode.ts
class BombPlantMode final : public IGameMode {
public:
    [[nodiscard]] GameModeEnum modeId() const override { return GameModeEnum::BombPlant; }

    std::unique_ptr<IPhaseHandler> createIdlePhase() override;
    std::unique_ptr<IPhaseHandler> createForceStartPhase() override;
    std::vector<TaskId>            setupModeTasks() override;

    void onPlayerDeath(Player& deadPlayer, Player* attacker) override;
    std::optional<int> getShopPointLimit(int attackerScore, int defenderScore) override;
    void onAlliesMarkerUpdate(Player& viewer, std::vector<Player*> const& groupPlayers) override;
    void openShop(Player& player) override;
    void applyLoadout(Player& player) override;
};

// GameModeRegistry::registerMode(BombPlantMode) + wires c4PhaseHooks() (C4Planted / RoundEnd phase factories).
void registerBombPlantMode();

} // namespace xbf::game
