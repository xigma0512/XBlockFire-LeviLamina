#pragma once

#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunDamageComponent.ts
class GunDamageComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunDamage;

    GunDamageComponent(IDamageTable near_, IDamageTable medium_, IDamageTable far_)
    : Component(kId), near(near_), medium(medium_), far(far_) {}

    [[nodiscard]] IDamageTable const& at(DamageDistanceType distance) const {
        switch (distance) {
        case DamageDistanceType::Near: return near;
        case DamageDistanceType::Medium: return medium;
        default: return far;
        }
    }

    const IDamageTable near;
    const IDamageTable medium;
    const IDamageTable far;
};

} // namespace xbf::game
