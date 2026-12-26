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
    // For a gun that takes the place of another one: buying must not get around the fire rate.
    // Nor around the spray.
    void takeOverFiring(GunActor const& old) {
        mFireReadyAt = old.mFireReadyAt;
        mSprayShots  = old.mSprayShots;
        mHeat        = old.mHeat;
        mLastShotMs  = old.mLastShotMs;
    }

    // The shots of the current spray, which ends when the gun has not fired for a while. Letting go of the trigger does not
    // end it.
    struct SprayShot {
        int    number; // 1 = the first
        double heat;   // how far the SprayFan is open, 0 to 1. Goes back while the gun does not fire
    };
    SprayShot               countShot();
    [[nodiscard]] SprayShot nextShot() const; // if it was fired now

private:
    std::uint64_t mFireReadyAt = 0; // tick of preciseClock::scheduler()
    int           mSprayShots  = 0;
    double        mHeat        = 0; // right after the last shot
    std::int64_t  mLastShotMs  = 0; // preciseClock::nowMs()
};

// A new, fully loaded gun, registered with ActorManager. Ids: ShopCatalog.cpp.
std::shared_ptr<GunActor> createGunActor(std::string const& id);

} // namespace xbf::game
