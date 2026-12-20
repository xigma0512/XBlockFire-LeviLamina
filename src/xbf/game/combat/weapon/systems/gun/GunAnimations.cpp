#include "xbf/game/combat/weapon/systems/gun/GunAnimations.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/weapon/components/gun/GunRecoilComponent.h"
#include "xbf/game/ui/media/Sound.h"

namespace xbf::game::GunAnimations {

void playGunFireAnimation(Player& owner, ItemActor const& gunActor) {
    auto* recoilComp = gunActor.getComponent<GunRecoilComponent>();
    if (recoilComp) {
        // camerashake add @s <level> <duration> rotational
        if (isSneaking(owner)) {
            cameraShake(owner, (float)recoilComp->scope_recoil.level, (float)recoilComp->scope_recoil.duration, true);
        } else {
            cameraShake(owner, (float)recoilComp->hipfire_recoil.level, (float)recoilComp->hipfire_recoil.duration, true);
        }
    }

    std::string sound = "xblockfire.fire." + gunActor.typeId;

    Sound::playPerspective(PerspectiveSoundRequest{
        .owner     = owner,
        .listeners = Targets(),
        .self      = sound,
        .world     = sound + ".3d",
        .location  = location(owner),
        .options   = SoundOptions{.volume = 4.0f},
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

void playGunRaiseAnimation(Player& owner, ItemActor const& gunActor) {
    std::string sound = "xblockfire.raise." + gunActor.typeId;

    Sound::playTo(sound, owner);
}

} // namespace xbf::game::GunAnimations
