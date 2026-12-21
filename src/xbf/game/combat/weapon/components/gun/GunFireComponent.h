#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/components/Component.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"

namespace xbf::game {

// components/gun/GunFireComponent.ts
class GunFireComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunFire;

    explicit GunFireComponent(decltype(GunConfigType::fire) const& fire)
    : Component(kId),
      fire_mode(fire.mode),
      release_to_fire(fire.releaseToFire),
      bullet_spread(fire.bulletSpread),
      fire_rate(fire.rate),
      burst_count(fire.burstCount),
      burst_interval(fire.burstInterval),
      silenced(fire.silenced),
      custom_scope(fire.customScope),
      worked_by_hand(fire.workedByHand) {}

    const FireModeEnum fire_mode;
    const bool         release_to_fire;
    const int          bullet_spread;
    const int          fire_rate;
    const int          burst_count;
    const int          burst_interval;
    const bool         silenced;
    const bool         custom_scope;
    const bool         worked_by_hand;
};

} // namespace xbf::game
