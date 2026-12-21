#pragma once

namespace xbf::game::WeaponSettings {

// config/weapon.json
struct Knife {
    int    damage           = 13;   // before armor; 40 hp: 4 hits unarmored or light armor, 5 with heavy
    double range            = 1.5;  // blocks from the eye to the target's hitbox
    double attacksPerSecond = 2.0;
    double moveSpeed        = 0.13; // movement speed while the knife is held (guns: 0.09 - 0.12)
};

struct Config {
    int version = 5;
    // Client-predicted fire sound / kick for the first shot of each press (FirePrediction.h).
    bool  clientPredictedFire = true;
    // Fire rate, raise, reload and knife in steps of 10 ms (PreciseClock.h); false = whole server ticks (50 ms).
    bool  preciseTiming = true;
    Knife knife{};
};

void          load();
Config const& get();

} // namespace xbf::game::WeaponSettings
