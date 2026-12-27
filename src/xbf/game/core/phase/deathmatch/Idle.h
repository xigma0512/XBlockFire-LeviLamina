#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"

namespace xbf::game {

class DeathmatchIdlePhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return DeathmatchPhaseEnum::Idle; }
    [[nodiscard]] int              currentTick() const override { return mCountdown.left(); }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    PhaseHelpers::WaitingCountdown mCountdown;
};

} // namespace xbf::game
