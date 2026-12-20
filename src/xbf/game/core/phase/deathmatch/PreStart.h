#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/ui/hud/views/DeathmatchActionView.h"

namespace xbf::game {

// modules/core/gamephase/deathmatch/PreStart.ts
class DeathmatchPreStartPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return DeathmatchPhaseEnum::PreStart; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    DeathmatchActionView mHud;
    int                  mCurrentTick = 10 * 20;
};

} // namespace xbf::game
