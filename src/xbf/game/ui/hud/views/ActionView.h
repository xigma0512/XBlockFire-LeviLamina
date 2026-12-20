#pragma once

#include "xbf/game/ui/InGameHud.h"

namespace xbf::game {

// ui/hud/views/ActionView.ts (BombPlant action / buying / round-end HUD)
class ActionView : public InGameHud {
public:
    void update() override;

private:
    void updateTitle();
    void updateSubtitle();
    void updateSidebar();
};

} // namespace xbf::game
