#pragma once

#include "xbf/api/Output.h"
#include "xbf/game/util/Targets.h"

#include <string>

namespace xbf::game {

// The owner hears `self`, and so does whoever has the owner's ears (setEars) or flies at the owner's head as a spectator:
// there the 3D variant, made to be heard from afar, is much too loud. Every other listener hears `world`.
struct PerspectiveSoundRequest {
    Player&      owner;
    Targets      listeners; // default = all players
    std::string  self;      // first-person variant (no location)
    std::string  world;     // 3D variant played at `location`
    Vec3         location;
    SoundOptions options = {}; // of the world sound; location is overridden by `location`
    bool         ownerHasIt = false; // the owner's client plays it by itself; the others with these ears need it
};

namespace Sound {
// player.playSound(id, options) for each target (default: all players).
void playTo(std::string const& soundId, Targets const& target = {}, SoundOptions const& options = {});
// dimension.playSound(id, location, options)
void playAt(std::string const& soundId, int dimId, Vec3 const& location, float volume = 1.0f, float pitch = 1.0f);
void playPerspective(PerspectiveSoundRequest const& request);

// What only the owner hears, and whoever has the owner's ears.
void playOwn(std::string const& soundId, Player& owner, SoundOptions const& options = {});
// Ends the `self` of a playPerspective().
void stopOwn(std::string const& soundId, Player& owner);

// Whose ears a player has instead of the own ones, nullptr: the own. Set by core/players/TeammateView.cpp.
using Ears = Player* (*)(Player const& listener);
void setEars(Ears ears);
bool hasEarsOf(Player const& listener, Player const& owner); // somebody else's: false for the owner
// Before the listener gets other ears, or the own ones back: ends the `self` sounds heard through them, e.g. a reload.
void leaveEars(Player& listener);
} // namespace Sound

} // namespace xbf::game
