#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"

namespace xbf::game {

// An admin ended the match early: cleans up like a game over, but at once and without a result. The id counts as
// "on the way to the lobby".
class StoppedPhase final : public IPhaseHandler {
public:
    [[nodiscard]] std::string_view phaseId() const override { return "stopped.gameover"; }
    [[nodiscard]] int              currentTick() const override { return -1; }

    void on_entry() override {}
    void on_running() override;
    void on_exit() override;
};

} // namespace xbf::game
