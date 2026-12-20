#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunOffsetComponent.ts
class GunOffsetComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunOffset;

    GunOffsetComponent(double hipfire, double scope, double movement)
    : Component(kId), hipfire(hipfire), scope(scope), movement(movement) {}

    const double hipfire;
    const double scope;
    const double movement;
};

} // namespace xbf::game
