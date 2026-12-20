#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

#include <string>

namespace xbf::game {

// components/EntityComponent.ts (spawnOptions is never used by any actor and has no C++ counterpart).
class EntityComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::Entity;

    explicit EntityComponent(std::string typeId) : Component(kId), entityTypeId(std::move(typeId)) {}

    const std::string entityTypeId;
};

} // namespace xbf::game
