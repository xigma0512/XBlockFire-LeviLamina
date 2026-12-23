#pragma once

#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"

#include "mc/world/item/ItemStack.h"

#include <memory>
#include <string>

namespace xbf::game {

// One gun of a player, or on the ground. Its item carries the `item:uuid` tag, by which ActorManager finds it again.
class GunActor {
public:
    explicit GunActor(GunConfigType const& config);

    GunConfigType const& config;
    const std::string    uuid;
    ItemStack            item;

    int ammo;
    int storageAmmo; // spare
};

// A new, fully loaded gun, registered with ActorManager. Ids: ShopCatalog.cpp.
std::shared_ptr<GunActor> createGunActor(std::string const& id);

} // namespace xbf::game
