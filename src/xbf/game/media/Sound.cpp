#include "xbf/game/media/Sound.h"

namespace xbf::game::Sound {

void playTo(std::string const& soundId, Targets const& target, SoundOptions const& options) {
    for (auto* player : target.resolve()) xbf::playSound(*player, soundId, options);
}

void playAt(std::string const& soundId, int dimId, Vec3 const& location, float volume, float pitch) {
    xbf::playSoundAt(dimId, soundId, location, volume, pitch);
}

void playPerspective(PerspectiveSoundRequest const& request) {
    if (!request.self.empty()) xbf::playSound(request.owner, request.self, {.pitch = request.selfPitch}); // empty = no sound for the owner

    auto listeners = request.listeners.resolve();
    std::erase(listeners, &request.owner);
    xbf::playSoundFor(listeners, request.world, request.location, request.options.volume, request.options.pitch);
}

} // namespace xbf::game::Sound
