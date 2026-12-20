#pragma once

#include "xbf/game/core/IGameMode.h"

namespace xbf::game {

// modules/core/gamemodes/Deathmatch/DeathmatchMode.ts
class DeathmatchMode final : public IGameMode {
public:
    [[nodiscard]] GameModeEnum modeId() const override { return GameModeEnum::Deathmatch; }

    std::unique_ptr<IPhaseHandler> createIdlePhase() override;
    std::unique_ptr<IPhaseHandler> createForceStartPhase() override;
    std::vector<TaskId>            setupModeTasks() override;

    void onPlayerDeath(Player& deadPlayer, Player* attacker) override;
    std::optional<int> getShopPointLimit(int attackerScore, int defenderScore) override;
    void openShop(Player& player) override;
    void applyLoadout(Player& player) override;
};

// GameModeRegistry::registerMode(DeathmatchMode)
void registerDeathmatchMode();

} // namespace xbf::game
