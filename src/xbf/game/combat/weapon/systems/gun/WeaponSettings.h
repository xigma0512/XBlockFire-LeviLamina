#pragma once

namespace xbf::game::WeaponSettings {

// config/weapon.json
struct Config {
    int version = 2;
    // Client-predicted fire sound / kick for the first shot of each press (FirePrediction.h).
    bool clientPredictedFire = true;
    // The drop key (Q) reloads the held gun instead of dropping it (GunReloadSystem). Guns are then given without
    // the lock-in-slot lock, otherwise the client never sends the drop; sneak + attack keeps working either way.
    bool dropKeyReload = true;
};

void          load();
Config const& get();

} // namespace xbf::game::WeaponSettings
