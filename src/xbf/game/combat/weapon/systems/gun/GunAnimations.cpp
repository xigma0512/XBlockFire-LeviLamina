#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Property.h"

#include <cmath>
#include <optional>

namespace xbf::game::GunAnimations {

namespace {
constexpr float WIDE_PITCH = 0.9f; // what the shooter hears of a wide shot

std::optional<RecoilConfig> shakeOf(Player& owner, GunActor const& gun, bool wide, double heat) {
    auto const& recoil = gun.config.recoil;
    if (Recoil::fans(gun)) {
        // Standing from the light one to the strong one, crouching up to the light one: there the player is in control.
        double light = recoil.scope.level;
        double level = isSneaking(owner) ? std::lerp(light / 2, light, heat) : std::lerp(light, recoil.hipfire.level, heat);
        return RecoilConfig{level, recoil.scope.duration};
    }
    if (gun.config.triggerSpread) return wide ? std::optional(recoil.hipfire) : std::nullopt;
    return isSneaking(owner) ? recoil.scope : recoil.hipfire;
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

void playGunFireAnimation(Player& owner, GunActor const& gunActor, bool firstOfPress, bool wide, double heat) {
    bool fans = Recoil::fans(gunActor);
    if (auto recoil = shakeOf(owner, gunActor, wide, heat)) cameraShake(owner, (float)recoil->level, (float)recoil->duration, true);

    // First-person fire animation: the attachable's controller (tools/rp/gen_gun_anim.py) kicks once per change.
    prop::setNative(owner, prop::kShotSeq, (prop::nativeInt(owner, prop::kShotSeq).value_or(0) + 1) % 16);

    std::string sound = "xblockfire.fire." + gunActor.config.id;

    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = owner,
        .listeners = Targets(),
        // The shooter's client already played the first shot of a press the moment the trigger was pressed
        // (FirePrediction); later full-auto shots keep the server sound, which is tick-exact.
        .self      = firstOfPress && FirePrediction::predictsFor(owner) ? std::string() : sound,
        .world     = sound + ".3d",
        .location  = location(owner),
        .options   = SoundOptions{.volume = gunActor.config.fire.silenced ? 1.0f : 4.0f}, // above 1 it also carries further
        .selfPitch = wide && !fans ? WIDE_PITCH : 1.0f,
    });
}

void playGunReloadAnimation(Player& owner, GunActor const& gunActor) {
    playForAll(owner, "xblockfire.reload." + gunActor.config.id, 4.0f);
}

void playGunBoltAnimation(Player& owner, GunActor const& gunActor) {
    playForAll(owner, "xblockfire.bolt." + gunActor.config.id, 2.0f);
}

void playGunRaiseAnimation(Player& owner, GunActor const& gunActor) {
    Sound::playTo("xblockfire.raise." + gunActor.config.id, owner);
}

} // namespace xbf::game::GunAnimations
