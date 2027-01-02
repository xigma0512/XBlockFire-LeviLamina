#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/player/MemberManager.h"

#include <algorithm>

namespace xbf::game::GunAnimations {

namespace {
constexpr double LEAST_SHAKE = 0.5; // of the shake of the open fan: the first shot of a spray is felt too

RecoilConfig shakeOf(Player& owner, GunActor const& gun, double heat) {
    auto const& recoil = isSneaking(owner) ? gun.config.recoil.scope : gun.config.recoil.hipfire;
    auto const& fan    = gun.config.sprayFan;
    if (!fan) return recoil;
    return RecoilConfig{(isSneaking(owner) ? fan->shakeSneaking : fan->shake) * std::max(heat, LEAST_SHAKE), recoil.duration};
}

void shake(Player& owner, RecoilConfig const& recoil) {
    cameraShake(owner, (float)recoil.level, (float)recoil.duration, true);
    for (auto* viewer : allPlayers())
        if (Sound::hasEarsOf(*viewer, owner)) cameraShake(*viewer, (float)recoil.level, (float)recoil.duration, true);
}

void playForAll(Player& owner, std::string const& sound, float volume) {
    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = owner,
        .listeners = MemberManager::getPlayers(MemberManager::roomOf(owner)),
        .self      = sound,
        .world     = sound + ".3d",
        .location  = location(owner),
        .options   = SoundOptions{.volume = volume},
    });
}

// First-person fire animation: the attachable's controller (tools/rp/gen_gun_anim.py) kicks once per change of the number. Shots
// do not fall on the ticks, so whoever sees the gun in first person is told at once, like the sound; the others see it with the
// next tick.
void kick(Player& owner, GunActor const& gun) {
    int before = prop::nativeInt(owner, prop::kShotSeq).value_or(0);
    int after  = (before + 1) % 16;
    // The sniper rifles come out from behind the scope with the shot: a number that is there before the gun would be missed. With
    // one shot at a time the tick does not matter.
    if (gun.config.fire.releaseToFire || !setPropertyNow(owner, prop::kShotSeq, after)) {
        prop::setNative(owner, prop::kShotSeq, after);
        return;
    }
    for (auto* viewer : allPlayers()) {
        // Another number: has only just turned to this teammate. TeammateView copies it with the next tick, which is no shot.
        if (Sound::hasEarsOf(*viewer, owner) && prop::nativeInt(*viewer, prop::kShotSeq).value_or(0) == before)
            setPropertyNow(*viewer, prop::kShotSeq, after);
    }
}
} // namespace

void playGunFireAnimation(Player& owner, GunActor const& gunActor, bool firstOfPress, double heat) {
    shake(owner, shakeOf(owner, gunActor, heat));

    kick(owner, gunActor);

    std::string sound = "xblockfire.fire." + gunActor.config.id;

    Sound::playPerspective(PerspectiveSoundRequest{
        .owner      = owner,
        .listeners  = MemberManager::getPlayers(MemberManager::roomOf(owner)),
        .self       = sound,
        .world      = sound + ".3d",
        .location   = location(owner),
        .options    = SoundOptions{.volume = gunActor.config.fire.silenced ? 1.0f : 4.0f}, // above 1 it also carries further
        // The shooter's client already played the first shot of a press the moment the trigger was pressed
        // (FirePrediction); later full-auto shots keep the server sound, which is tick-exact.
        .ownerHasIt = firstOfPress && FirePrediction::predictsFor(owner),
    });
}

void playGunReloadAnimation(Player& owner, GunActor const& gunActor) {
    playForAll(owner, "xblockfire.reload." + gunActor.config.id, 4.0f);
}

void playGunBoltAnimation(Player& owner, GunActor const& gunActor) {
    playForAll(owner, "xblockfire.bolt." + gunActor.config.id, 2.0f);
}

void playGunRaiseAnimation(Player& owner, GunActor const& gunActor) {
    Sound::playOwn("xblockfire.raise." + gunActor.config.id, owner);
}

} // namespace xbf::game::GunAnimations
