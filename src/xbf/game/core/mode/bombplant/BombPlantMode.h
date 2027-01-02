#pragma once

#include "xbf/game/core/IGameMode.h"

namespace xbf::game {

class BombPlantMode final : public IGameMode {
public:
    [[nodiscard]] GameModeEnum modeId() const override { return GameModeEnum::BombPlant; }

    std::unique_ptr<IPhaseHandler> createIdlePhase() override;
    std::unique_ptr<IPhaseHandler> createForceStartPhase() override;

    void prepareMatch(Room& room) override;
    void onPlayerDeath(Room& room, Player& deadPlayer, Player* attacker, Vec3 const& place) override;
    char const* shopClosedReason(Player& player) override;
    void applyLoadout(Player& player) override;
};

void registerBombPlantMode();

} // namespace xbf::game
