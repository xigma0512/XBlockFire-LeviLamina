#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/phase/IPhaseHandler.h"

#include <memory>
#include <optional>
#include <vector>

namespace xbf::game {

// modules/core/gamemodes/IGameMode.d.ts. Optional TS methods have no-op defaults.
// Implementations are stateless singletons registered with GameModeRegistry::registerMode().
class IGameMode {
public:
    virtual ~IGameMode() = default;

    [[nodiscard]] virtual GameModeEnum modeId() const = 0;

    // May return nullptr only for the built-in null fallback mode (no mode registered).
    virtual std::unique_ptr<IPhaseHandler> createIdlePhase()       = 0;
    virtual std::unique_ptr<IPhaseHandler> createForceStartPhase() = 0;

    // Scheduler tasks started for the room; cancelled by GameRoom::close().
    // (Per PORTING.md the old AlliesMarker.updateMark() 3-tick loop becomes `MarkerUtils::updateMark()`.)
    virtual std::vector<TaskId> setupModeTasks() = 0;

    // `attacker` is null for suicide / environment / non-player killers.
    virtual void onPlayerDeath(Player& /*deadPlayer*/, Player* /*attacker*/) {}
    // nullopt => caller falls back to its default.
    virtual std::optional<int> getShopPointLimit(int /*attackerScore*/, int /*defenderScore*/) { return std::nullopt; }
    virtual void onAlliesMarkerUpdate(Player& /*viewer*/, std::vector<Player*> const& /*groupPlayers*/) {}
    virtual void openShop(Player& /*player*/) {}
    virtual void applyLoadout(Player& /*player*/) {}
};

} // namespace xbf::game
