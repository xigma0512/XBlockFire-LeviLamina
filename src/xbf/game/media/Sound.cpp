#include "xbf/game/media/Sound.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Server.h"

#include "mc/world/actor/player/Player.h"

#include <set>
#include <unordered_map>

namespace xbf::game::Sound {

namespace {
constexpr double AT_THE_HEAD = 6; // blocks between a spectator in free flight and the owner of a sound

Ears                                                gEars = nullptr;
std::unordered_map<PlayerId, std::set<std::string>> gBorrowed; // `self` sounds that somebody has heard through the ears they have now

bool hasEarsOf(Player const& listener, Player const& owner) {
    return gEars && &listener != &owner && gEars(listener) == &owner;
}

bool fliesAtHeadOf(Player const& listener, Player const& owner) {
    return gameModeOf(listener) == GameMode::Spectator && dimensionOf(listener) == dimensionOf(owner)
        && math::distance(headLocation(listener), headLocation(owner)) < AT_THE_HEAD;
}
} // namespace

void playTo(std::string const& soundId, Targets const& target, SoundOptions const& options) {
    for (auto* player : target.resolve()) xbf::playSound(*player, soundId, options);
}

void playAt(std::string const& soundId, int dimId, Vec3 const& location, float volume, float pitch) {
    xbf::playSoundAt(dimId, soundId, location, volume, pitch);
}

void playPerspective(PerspectiveSoundRequest const& request) {
    if (!request.ownerHasIt) xbf::playSound(request.owner, request.self);

    auto listeners = request.listeners.resolve();
    std::erase_if(listeners, [&](Player* listener) {
        if (listener == &request.owner) return true;
        bool borrowed = hasEarsOf(*listener, request.owner);
        if (!borrowed && !fliesAtHeadOf(*listener, request.owner)) return false;
        if (borrowed) gBorrowed[idOf(*listener)].insert(request.self);
        xbf::playSound(*listener, request.self);
        return true;
    });
    xbf::playSoundFor(listeners, request.world, request.location, request.options.volume, request.options.pitch);
}

void playOwn(std::string const& soundId, Player& owner, SoundOptions const& options) {
    xbf::playSound(owner, soundId, options);
    for (auto* listener : allPlayers())
        if (hasEarsOf(*listener, owner)) xbf::playSound(*listener, soundId, options);
}

void stopOwn(std::string const& soundId, Player& owner) {
    for (auto* listener : allPlayers())
        // a spectator may have flown away meanwhile
        if (listener == &owner || hasEarsOf(*listener, owner) || gameModeOf(*listener) == GameMode::Spectator) stopSound(*listener, soundId);
}

void setEars(Ears ears) {
    gEars = ears;
    gBorrowed.clear();
}

void leaveEars(Player& listener) {
    auto it = gBorrowed.find(idOf(listener));
    if (it == gBorrowed.end()) return;
    for (auto const& soundId : it->second) stopSound(listener, soundId);
    gBorrowed.erase(it);
}

} // namespace xbf::game::Sound
