#pragma once

#include <string>

namespace xbf::game::WeaponSettings {

// config/weapon.json
struct Knife {
    int    damage           = 13;   // before armor; 40 hp: 4 hits unarmored or light armor, 5 with heavy
    double range            = 1.5;  // blocks from the eye to the target's hitbox
    double attacksPerSecond = 2.0;
    double moveSpeed        = 0.13; // movement speed while the knife is held (guns: 0.08 - 0.12), before moveSpeedScale
};

struct LagCompensation {
    bool enabled = true;
    // Upper limit: the higher, the later after reaching cover one can still be hit.
    int maxRewindMs = 250;
    // How long clients take to show a movement, on top of the ping: the same for everyone (docs/TECHNICAL.md).
    int interpolationMs = 140;
};

struct Config {
    int version = 8;
    // Client-predicted fire sound / kick for the first shot of each press (FirePrediction.h).
    bool  clientPredictedFire = true;
    // Fire rate, raise, reload and knife in steps of 10 ms (PreciseClock.h); false = whole server ticks (50 ms).
    bool  preciseTiming = true;
    // Multiplies the movement speed with anything in the hand, also with nothing.
    double moveSpeedScale = 0.92;
    // Swift Sneak on the team leggings (TeamArmor.h): sneaking at 0.3 (0), 0.45 (1), 0.6 (2) or 0.75 (3) of the walking speed.
    int swiftSneakLevel = 1;
    // The recoil of the AK47 and the UMP45 when the server starts: "climb", "view" or "step" (Recoil.h).
    std::string recoilMode = "climb";
    // Only with "step": the guns scatter after the first shots of a spray; false = every shot is accurate.
    bool sprayLimit = true;
    LagCompensation lagCompensation{};
    Knife knife{};
};

void          load();
Config const& get();

} // namespace xbf::game::WeaponSettings
