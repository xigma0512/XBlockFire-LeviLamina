#pragma once

#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"
#include "xbf/game/util/RoomId.h"

#include "mc/world/item/ItemStack.h"

#include <cstdint>
#include <memory>
#include <string>

namespace xbf::game {

// One gun of a player, or on the ground. Its item carries the `item:uuid` tag, by which ActorManager finds it again.
class GunActor {
public:
    GunActor(GunConfigType const& config, RoomId room);

    GunConfigType const& config;
    const std::string    uuid;
    RoomId const         room; // ended with its match (ActorManager::clear)
    ItemStack            item;

    int ammo;
    int storageAmmo; // spare

    // The time until the next shot belongs to the gun: it runs on while the gun is put away or lies on the ground.
    void              startFireCooldown();      // for the fire rate
    [[nodiscard]] int fireCooldownLeft() const; // steps of preciseClock, 0: ready
    // For a gun that takes the place of another one: buying must not get around the fire rate or the spray.
    void takeOverFiring(GunActor const& old) {
        mFireReadyAt = old.mFireReadyAt;
        mHeat        = old.mHeat;
        mLastShotMs  = old.mLastShotMs;
    }

    // How far the SprayFan is open, 0 to 1. Every shot opens it further, and it closes while the gun does not fire; letting go
    // of the trigger alone does not close it.
    [[nodiscard]] double heat() const; // now
    double               countShot();  // the heat of this shot, which counts from the next one on

private:
    std::uint64_t mFireReadyAt = 0; // tick of preciseClock::scheduler()
    double        mHeat        = 0; // right after the last shot
    std::int64_t  mLastShotMs  = 0; // preciseClock::nowMs()
};

// A new, fully loaded gun, registered with ActorManager. Ids: ShopCatalog.cpp.
std::shared_ptr<GunActor> createGunActor(std::string const& id, RoomId room);

} // namespace xbf::game
