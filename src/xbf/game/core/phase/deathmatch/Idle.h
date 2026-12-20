#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/ui/hud/views/WaitingView.h"

namespace xbf::game {

// modules/core/gamephase/deathmatch/Idle.ts
class DeathmatchIdlePhase final : public IPhaseHandler {
public:
    static constexpr int COUNTDOWN_TIME = 20 * 20;

    [[nodiscard]] std::string_view phaseId() const override { return DeathmatchPhaseEnum::Idle; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    WaitingView mHud;
    int         mCurrentTick = COUNTDOWN_TIME;
};

} // namespace xbf::game
