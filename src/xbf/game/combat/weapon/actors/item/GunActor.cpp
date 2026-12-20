#include "xbf/game/combat/weapon/actors/item/GunActor.h"

#include "xbf/game/combat/weapon/components/ItemComponent.h"
#include "xbf/game/combat/weapon/components/ItemWeightComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunDamageComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunFireComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunMagazineComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunOffsetComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunRaiseComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunRecoilComponent.h"
#include "xbf/game/combat/weapon/components/gun/GunReloadComponent.h"

namespace xbf::game {

GunActor::GunActor(GunConfigType const& config) : ItemActor(config.id, xbf::makeItem(config.itemTypeId, 1)) {
    setComponent(std::make_shared<ItemComponent>(ItemComponentData{
        .nametag     = config.item.nametag,
        .lore        = config.item.lore,
        .keepOnDeath = config.item.keepOnDeath,
        .lockMode    = config.item.lockMode,
    }));
    setComponent(std::make_shared<ItemWeightComponent>(config.weight));
    setComponent(std::make_shared<GunComponent>(config.gunTypeId));
    setComponent(std::make_shared<GunRaiseComponent>(config.raiseTime));
    setComponent(std::make_shared<GunMagazineComponent>(config.magazine.ammo, config.magazine.count));
    setComponent(std::make_shared<GunFireComponent>(
        config.fire.mode, config.fire.releaseToFire, config.fire.bulletSpread, config.fire.rate
    ));
    setComponent(std::make_shared<GunRecoilComponent>(
        Recoil{config.recoil.scope.level, config.recoil.scope.duration},
        Recoil{config.recoil.hipfire.level, config.recoil.hipfire.duration}
    ));
    setComponent(std::make_shared<GunDamageComponent>(config.damage.near, config.damage.medium, config.damage.far));
    setComponent(std::make_shared<GunReloadComponent>(config.reload.time));
    setComponent(std::make_shared<GunOffsetComponent>(config.offset.hipfire, config.offset.scope, config.offset.movement));

    finalizeItem();
}

} // namespace xbf::game
