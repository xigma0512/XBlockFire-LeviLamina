#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"

namespace xbf::game {

// modules/core/gamephase/BlankPhaseHandler.ts: initial phase; hands over to the active mode's idle phase.
class BlankPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return "blank"; }
    [[nodiscard]] int              currentTick() const override { return -1; }

    void on_entry() override {}
    void on_running() override;
    void on_exit() override {}
};

} // namespace xbf::game
