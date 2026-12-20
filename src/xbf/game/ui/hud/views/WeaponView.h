#pragma once

#include "xbf/game/ui/InGameHud.h"

namespace xbf::game {

// ui/hud/views/WeaponView.ts: ammo / invincibility actionbar for players holding a gun.
class WeaponView : public InGameHud {
public:
    void update() override;

    // world.afterEvents.worldLoad -> system.runInterval(() => new WeaponView().update()) (every tick).
    static void init();
    static void shutdown();

private:
    void updateActionbar();
};

} // namespace xbf::game
