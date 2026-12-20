#pragma once

namespace xbf::game {

// ui/InGameHud.d.ts: per-phase HUD view, updated once per phase tick.
class InGameHud {
public:
    virtual ~InGameHud() = default;
    virtual void update() = 0;
};

} // namespace xbf::game
