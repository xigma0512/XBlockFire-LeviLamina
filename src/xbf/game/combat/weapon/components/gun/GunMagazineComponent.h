#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunMagazineComponent.ts: ammo / storageAmmo are mutable runtime state.
class GunMagazineComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunMagazine;

    GunMagazineComponent(int ammo, int count) : Component(kId), ammo(ammo), storageAmmo(ammo * count), capacity(ammo) {}

    int       ammo;
    int       storageAmmo;
    const int capacity;
};

} // namespace xbf::game
