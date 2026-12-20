#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/ItemWeightComponent.ts
class ItemWeightComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::ItemWeight;

    explicit ItemWeightComponent(double weight) : Component(kId), weight(weight) {}

    const double weight;
};

} // namespace xbf::game
