#pragma once

#include "xbf/game/ui/InGameHud.h"

namespace xbf::game {

// ui/hud/views/DeathmatchActionView.ts
class DeathmatchActionView : public InGameHud {
public:
    void update() override;

private:
    void updateTitle();
    void updateSidebar();
};

} // namespace xbf::game
