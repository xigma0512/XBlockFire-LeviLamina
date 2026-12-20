#pragma once

namespace xbf::game::WeaponSettings {

// config/weapon.json
struct Config {
    int version = 3;
    // Client-predicted fire sound / kick for the first shot of each press (FirePrediction.h).
    bool clientPredictedFire = true;
};

void          load();
Config const& get();

} // namespace xbf::game::WeaponSettings
