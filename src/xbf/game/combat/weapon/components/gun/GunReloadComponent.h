#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunReloadComponent.ts
class GunReloadComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunReload;

    explicit GunReloadComponent(int reloadTime) : Component(kId), reload_time(reloadTime) {}

    const int reload_time;
};

} // namespace xbf::game
