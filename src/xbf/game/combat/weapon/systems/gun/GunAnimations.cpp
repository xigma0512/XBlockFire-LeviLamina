#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/weapon/components/gun/GunFireComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunRecoilComponent.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Property.h"

namespace xbf::game::GunAnimations {

void playGunFireAnimation(Player& owner, ItemActor const& gunActor, bool firstOfPress) {
    auto* recoilComp = gunActor.getComponent<GunRecoilComponent>();
    if (recoilComp) {
        // camerashake add @s <level> <duration> rotational
        if (isSneaking(owner)) {
            cameraShake(owner, (float)recoilComp->scope_recoil.level, (float)recoilComp->scope_recoil.duration, true);
        } else {
            cameraShake(owner, (float)recoilComp->hipfire_recoil.level, (float)recoilComp->hipfire_recoil.duration, true);
        }
    }

    // First-person fire animation: the attachable's controller (tools/rp/gen_gun_anim.py) kicks once per change.
    prop::setNative(owner, prop::kShotSeq, (prop::nativeInt(owner, prop::kShotSeq).value_or(0) + 1) % 16);

    std::string sound    = "xblockfire.fire." + gunActor.typeId;
    auto*       fireComp = gunActor.getComponent<GunFireComponent>();
    bool        silenced = fireComp && fireComp->silenced;

    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = owner,
        .listeners = Targets(),
        // The shooter's client already played the first shot of a press the moment the trigger was pressed
        // (FirePrediction); later full-auto shots keep the server sound, which is tick-exact.
        .self      = firstOfPress && FirePrediction::predictsFor(owner) ? std::string() : sound,
        .world     = sound + ".3d",
        .location  = location(owner),
        .options   = SoundOptions{.volume = silenced ? 1.0f : 4.0f}, // above 1 it also carries further
    });
}

void playGunReloadAnimation(Player& owner, ItemActor const& gunActor) {
    std::string sound = "xblockfire.reload." + gunActor.typeId;

    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = owner,
        .listeners = Targets(),
        .self      = sound,
        .world     = sound + ".3d",
        .location  = location(owner),
        .options   = SoundOptions{.volume = 4.0f},
    });
}

void playGunBoltAnimation(Player& owner, ItemActor const& gunActor) {
    std::string sound = "xblockfire.bolt." + gunActor.typeId;

    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = owner,
        .listeners = Targets(),
        .self      = sound,
        .world     = sound + ".3d",
        .location  = location(owner),
        .options   = SoundOptions{.volume = 2.0f},
    });
}

void playGunRaiseAnimation(Player& owner, ItemActor const& gunActor) {
    std::string sound = "xblockfire.raise." + gunActor.typeId;

    Sound::playTo(sound, owner);
}

} // namespace xbf::game::GunAnimations
