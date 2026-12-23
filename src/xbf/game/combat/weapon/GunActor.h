#pragma once

#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"

#include "mc/world/item/ItemStack.h"

#include <cstdint>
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

    // The time until the next shot belongs to the gun: it runs on while the gun is put away or lies on the ground.
    void              startFireCooldown();      // for the fire rate
    [[nodiscard]] int fireCooldownLeft() const; // steps of preciseClock, 0: ready
    // A gun that takes the place of the same gun: buying it again must not get around the fire rate.
    void takeOverCooldown(GunActor const& old) { mFireReadyAt = old.mFireReadyAt; }

private:
    std::uint64_t mFireReadyAt = 0; // tick of preciseClock::scheduler()
};

// A new, fully loaded gun, registered with ActorManager. Ids: ShopCatalog.cpp.
std::shared_ptr<GunActor> createGunActor(std::string const& id);

} // namespace xbf::game
