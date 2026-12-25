#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"

namespace xbf::game {

// An admin ended the match early: cleans up like a game over, but at once and without a result. Then the lobby follows
// (the id counts as "on the way" there), or with `restart` a new match from its beginning.
class StoppedPhase final : public IPhaseHandler {
public:
    explicit StoppedPhase(bool restart = false) : mRestart(restart) {}

    [[nodiscard]] std::string_view phaseId() const override { return mRestart ? "stopped.restart" : "stopped.gameover"; }
    [[nodiscard]] int              currentTick() const override { return -1; }

    void on_entry() override {}
    void on_running() override;
    void on_exit() override;

private:
    bool mRestart;
};

} // namespace xbf::game
