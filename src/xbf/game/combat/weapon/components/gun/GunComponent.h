#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunComponent.ts
class GunComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::Gun;

    explicit GunComponent(GunTypeEnum gunTypeId) : Component(kId), gunTypeId(gunTypeId) {}

    const GunTypeEnum gunTypeId;
};

} // namespace xbf::game
