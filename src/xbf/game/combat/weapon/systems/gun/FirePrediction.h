#pragma once

class Player;

namespace xbf::game::FirePrediction {

// Client-predicted gun fire.
//
// The resource pack plays the fire sound and a weapon kick on the shooter's own client the moment the trigger is
// pressed (player.entity.json, controller.animation.xbf.predicted_fire), instead of waiting for the server round
// trip and tick. Only the first shot of a press is predicted, and only for guns held down to fire: a client-timed full-auto loop
// drifts from the server's tick-exact interval, so later full-auto shots keep the server sound.
//
// The client cannot know server-side gun state, so every tick the server publishes the client-synced enum property
// player:predict_gun = the gun a press would really fire now (holding a gun, magazine not empty, not reloading,
// raise finished, fire rate not cooling down, items usable), or "none". The client decides on the frame the trigger
// goes down, exactly like the server decides when the press arrives; a press made while it is "none" is never
// predicted (a held trigger does not fire on the server either). The server mutes the shooter's own copy of the
// sound only when the per-tick history shows the client saw the gun as fireable at press time (see predictsFor).
//
// config/weapon.json "clientPredictedFire" (WeaponSettings; false = server-driven sound for everyone).

void init();
void shutdown();

// Whether the shooter's own client played the sound of the first shot of the press that is being fired now.
bool predictsFor(Player& player);

// Publish "none" right away (before the next tick's update) and forget the history: used when Q interrupts firing.
void suppress(Player& player);

} // namespace xbf::game::FirePrediction
