#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

namespace xbf::game {

// components/gun/GunRaiseComponent.ts
class GunRaiseComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::GunRaise;

    explicit GunRaiseComponent(int raiseTime) : Component(kId), raise_time(raiseTime) {}

    const int raise_time;
};

} // namespace xbf::game
