#pragma once

#include "xbf/api/Output.h"
#include "xbf/game/util/Targets.h"

#include <string>

namespace xbf::game {

// ui/media/Sound.ts
struct PerspectiveSoundRequest {
    Player&      owner;
    Targets      listeners; // default = all players
    std::string  self;      // first-person variant (played to owner, no location)
    std::string  world;     // 3D variant played to every other listener at `location`
    Vec3         location;
    SoundOptions selfOptions = {};
    SoundOptions options     = {}; // location is overridden by `location`
};

namespace Sound {
// player.playSound(id, options) for each target (default: all players).
void playTo(std::string const& soundId, Targets const& target = {}, SoundOptions const& options = {});
// dimension.playSound(id, location, options)
void playAt(std::string const& soundId, int dimId, Vec3 const& location, float volume = 1.0f, float pitch = 1.0f);
void playPerspective(PerspectiveSoundRequest const& request);
} // namespace Sound

} // namespace xbf::game
