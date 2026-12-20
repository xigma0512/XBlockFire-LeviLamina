#pragma once

class Player;

namespace xbf::game::FirePrediction {

// Client-predicted gun fire.
//
// The resource pack plays the fire sound and a weapon kick on the shooter's own client the moment the trigger is
// pressed (player.entity.json, controller.animation.xbf.predicted_fire), instead of waiting for the server round
// trip and tick. Only the first shot of a press (or the AWP release) is predicted: a client-timed full-auto loop
// drifts from the server's tick-exact interval, so later full-auto shots keep the server sound. The client keeps its
// own fire-rate cooldown from the predicted shot, mirroring the server's.
//
// The client cannot know server-side gun state, so every tick the server publishes the client-synced enum property
// player:predict_gun = the gun a press would really fire now (holding a gun, magazine not empty, not reloading,
// raise finished, items usable), or "none". The client needs no item queries. For a predicted shot the server does
// not send the fire sound to the shooter (others still get the 3D sound), so it is not heard twice.
//
// config/weapon.json: { "clientPredictedFire": true } (false = old behaviour: server-driven sound for everyone).

struct Config {
    int  version             = 1;
    bool clientPredictedFire = true;
};

void init();
void shutdown();

Config const& config();

// Whether the shooter's own client plays the fire sound itself.
bool predictsFor(Player& player);

} // namespace xbf::game::FirePrediction
