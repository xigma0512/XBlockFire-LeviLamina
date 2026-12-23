#pragma once

#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"

namespace xbf::game {

class DeathmatchPreStartPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return DeathmatchPhaseEnum::PreStart; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

private:
    void begin();

    bool mBegun       = false; // false: waiting for the map to load
    int mCurrentTick = DeathmatchConfig::PRE_START_TIME;
};

} // namespace xbf::game
