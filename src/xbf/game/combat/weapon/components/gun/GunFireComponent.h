#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunFireComponent.ts
class GunFireComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunFire;

    GunFireComponent(FireModeEnum fireMode, bool releaseToFire, int bulletSpread, int fireRate)
    : Component(kId), fire_mode(fireMode), release_to_fire(releaseToFire), bullet_spread(bulletSpread), fire_rate(fireRate) {}

    const FireModeEnum fire_mode;
    const bool         release_to_fire;
    const int          bullet_spread;
    const int          fire_rate;
};

} // namespace xbf::game
