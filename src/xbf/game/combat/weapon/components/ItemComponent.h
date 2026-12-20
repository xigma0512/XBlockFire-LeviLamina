#pragma once

#include "xbf/game/combat/weapon/components/Component.h"

#include "mc/world/item/ItemLockMode.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game {

// components/ItemComponent.ts
struct ItemComponentData {
    std::optional<std::string>              nametag;
    std::optional<std::vector<std::string>> lore;
    bool                                    keepOnDeath = false;
    ItemLockMode                            lockMode    = ItemLockMode::None;
    // canDestroy / canPlaceOn: never set by any config and unsupported by the platform layer.
    std::optional<std::vector<std::string>> canDestroy;
    std::optional<std::vector<std::string>> canPlaceOn;
};

class ItemComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::Item;

    explicit ItemComponent(ItemComponentData data)
    : Component(kId),
      nametag(std::move(data.nametag)),
      lore(std::move(data.lore)),
      keepOnDeath(data.keepOnDeath),
      lockMode(data.lockMode),
      canDestroy(std::move(data.canDestroy)),
      canPlaceOn(std::move(data.canPlaceOn)) {}

    const std::optional<std::string>              nametag;
    const std::optional<std::vector<std::string>> lore;
    const bool                                    keepOnDeath;
    const ItemLockMode                            lockMode;
    const std::optional<std::vector<std::string>> canDestroy;
    const std::optional<std::vector<std::string>> canPlaceOn;
};

} // namespace xbf::game
