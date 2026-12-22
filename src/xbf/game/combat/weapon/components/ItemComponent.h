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
};

class ItemComponent : public Component {
public:
    static constexpr ComponentId kId = ComponentId::Item;

    explicit ItemComponent(ItemComponentData data)
    : Component(kId),
      nametag(std::move(data.nametag)),
      lore(std::move(data.lore)),
      keepOnDeath(data.keepOnDeath),
      lockMode(data.lockMode) {}

    const std::optional<std::string>              nametag;
    const std::optional<std::vector<std::string>> lore;
    const bool                                    keepOnDeath;
    const ItemLockMode                            lockMode;
};

} // namespace xbf::game
