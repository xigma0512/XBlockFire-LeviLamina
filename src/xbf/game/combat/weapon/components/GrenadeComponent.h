#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/components/Component.h"

#include <optional>
#include <string>

namespace xbf::game {

// components/GrenadeComponent.ts
struct GrenadeComponentData {
    GrenadeTypeEnum            grenadeTypeId;
    int                        executeDelay;
    std::optional<std::string> throwing_sound;
    std::optional<std::string> explode_sound;
    std::optional<std::string> bounce_sound;
};

class GrenadeComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::Grenade;

    explicit GrenadeComponent(GrenadeComponentData data)
    : Component(kId),
      grenadeTypeId(data.grenadeTypeId),
      executeDelay(data.executeDelay),
      throwing_sound(std::move(data.throwing_sound)),
      explode_sound(std::move(data.explode_sound)),
      bounce_sound(std::move(data.bounce_sound)) {}

    const GrenadeTypeEnum            grenadeTypeId;
    const int                        executeDelay;
    const std::optional<std::string> throwing_sound;
    const std::optional<std::string> explode_sound;
    const std::optional<std::string> bounce_sound;
};

} // namespace xbf::game
