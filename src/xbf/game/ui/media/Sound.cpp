#include "xbf/game/ui/media/Sound.h"

namespace xbf::game::Sound {

void playTo(std::string const& soundId, Targets const& target, SoundOptions const& options) {
    for (auto* player : target.resolve()) xbf::playSound(*player, soundId, options);
}

void playAt(std::string const& soundId, int dimId, Vec3 const& location, float volume, float pitch) {
    xbf::playSoundAt(dimId, soundId, location, volume, pitch);
}

void playPerspective(PerspectiveSoundRequest const& request) {
    SoundOptions selfOpts = request.selfOptions;
    if (!request.self.empty()) xbf::playSound(request.owner, request.self, selfOpts); // empty = no sound for the owner

    auto const ownerName = nameOf(request.owner);
    for (auto* player : request.listeners.resolve()) {
        if (nameOf(*player) == ownerName) continue;
        SoundOptions opts = request.options;
        opts.location     = request.location;
        xbf::playSound(*player, request.world, opts);
    }
}

} // namespace xbf::game::Sound
