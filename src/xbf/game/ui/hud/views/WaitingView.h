#pragma once

#include "xbf/game/ui/InGameHud.h"

namespace xbf::game {

// Lobby countdown HUD
class WaitingView : public InGameHud {
public:
    void update() override;

private:
    void updateSubtitle();
    void updateSidebar();
};

} // namespace xbf::game
