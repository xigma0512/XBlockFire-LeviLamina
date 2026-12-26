#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Property.h"

#include <optional>

namespace xbf::game::GunAnimations {

namespace {
std::optional<RecoilConfig> shakeOf(Player& owner, GunActor const& gun, double heat) {
    auto const& recoil = isSneaking(owner) ? gun.config.recoil.scope : gun.config.recoil.hipfire;
    auto const& fan    = gun.config.sprayFan;
    if (!fan) return recoil;
    if (heat <= 0) return std::nullopt;
    return RecoilConfig{(isSneaking(owner) ? fan->shakeSneaking : fan->shake) * heat, recoil.duration};
}

void playForAll(Player& owner, std::string const& sound, float volume) {
    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = owner,
        .listeners = Targets(),
        .self      = sound,
        .world     = sound + ".3d",
        .location  = location(owner),
        .options   = SoundOptions{.volume = volume},
    });
}
} // namespace

void playGunFireAnimation(Player& owner, GunActor const& gunActor, bool firstOfPress, double heat) {
    if (auto recoil = shakeOf(owner, gunActor, heat)) cameraShake(owner, (float)recoil->level, (float)recoil->duration, true);

    // First-person fire animation: the attachable's controller (tools/rp/gen_gun_anim.py) kicks once per change.
    prop::setNative(owner, prop::kShotSeq, (prop::nativeInt(owner, prop::kShotSeq).value_or(0) + 1) % 16);

    std::string sound = "xblockfire.fire." + gunActor.config.id;

    Sound::playPerspective(PerspectiveSoundRequest{
        .owner      = owner,
        .listeners  = Targets(),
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
