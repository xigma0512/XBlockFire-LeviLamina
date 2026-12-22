#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

class ProjectileReboundComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::ProjectileRebound;

    explicit ProjectileReboundComponent(double bounceFactor) : Component(kId), bounceFactor(bounceFactor) {}

    const double bounceFactor;
};

} // namespace xbf::game
