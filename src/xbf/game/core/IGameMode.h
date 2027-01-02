#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/phase/IPhaseHandler.h"

#include <memory>

namespace xbf::game {

// Optional methods have no-op defaults.
// Implementations are stateless singletons registered with GameModeRegistry::registerMode().
class IGameMode {
public:
    virtual ~IGameMode() = default;

    [[nodiscard]] virtual GameModeEnum modeId() const = 0;

    // May return nullptr only for the built-in null fallback mode (no mode registered).
    virtual std::unique_ptr<IPhaseHandler> createIdlePhase()       = 0;
    virtual std::unique_ptr<IPhaseHandler> createForceStartPhase() = 0;

    // A match begins, before its first phase: draws the teams and resets equipment, scores and statistics. Whatever was
    // before (the lobby, or a match that is started over) has been cleaned up.
    virtual void prepareMatch(Room& /*room*/) {}
    // `attacker` is null for suicide / environment / non-player killers. `place`: of the death, the body may be back at the
    // world spawn already.
    virtual void onPlayerDeath(Room& /*room*/, Player& /*deadPlayer*/, Player* /*attacker*/, Vec3 const& /*place*/) {}
    // Lang key of why the shop is closed for this player, nullptr when it is open.
    virtual char const* shopClosedReason(Player& player) = 0;
    virtual void applyLoadout(Player& /*player*/) {}
};

} // namespace xbf::game
