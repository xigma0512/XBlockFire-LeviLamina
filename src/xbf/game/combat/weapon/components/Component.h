#pragma once

namespace xbf::game {

// components/Component.ts: component ids (the keys of `ComponentTypes`).
enum class ComponentId {
    Gun,
    GunFire,
    GunRecoil,
    GunReload,
    GunOffset,
    GunMagazine,
    GunDamage,
    GunRaise,
    Item,
    ItemWeight,
    Entity,
    ProjectileRebound,
    Grenade,
};

class Component {
public:
    explicit Component(ComponentId id) : componentId(id) {}
    virtual ~Component() = default;

    const ComponentId componentId;
};

} // namespace xbf::game
