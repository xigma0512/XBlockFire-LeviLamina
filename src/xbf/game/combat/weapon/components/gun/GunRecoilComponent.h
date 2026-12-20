#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunRecoilComponent.ts
struct Recoil {
    double level;
    double duration;
};

class GunRecoilComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunRecoil;

    GunRecoilComponent(Recoil scope, Recoil hipfire) : Component(kId), scope_recoil(scope), hipfire_recoil(hipfire) {}

    const Recoil scope_recoil;
    const Recoil hipfire_recoil;
};

} // namespace xbf::game
