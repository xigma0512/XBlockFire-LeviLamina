#include "xbf/game/combat/weapon/GunActor.h"

#include "xbf/api/Items.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/util/Common.h"
#include "xbf/game/util/Property.h"

#include <algorithm>

namespace xbf::game {

GunActor::GunActor(GunConfigType const& config)
: config(config),
  uuid(randomUUID()),
  item(makeItem(config.itemTypeId)),
  ammo(config.magazine.ammo),
  storageAmmo(config.magazine.ammo * config.magazine.count) {
    setNameTag(item, config.nametag);
    setLore(item, {});
    setKeepOnDeath(item, true);
    setLockMode(item, ItemLockMode::LockInSlot);
    prop::setItemUuid(item, uuid); // last, so that no later change of the item can drop it
}

void GunActor::startFireCooldown() {
    mFireReadyAt = preciseClock::scheduler().currentTick() + (std::uint64_t)preciseClock::steps(config.fire.rate);
}

int GunActor::fireCooldownLeft() const {
    auto now = preciseClock::scheduler().currentTick();
    return mFireReadyAt > now ? (int)(mFireReadyAt - now) : 0;
}

GunActor::SprayShot GunActor::countShot() {
    SprayShot shot{sprayLength() + 1, climb(), 0};
    if (auto const& climbing = config.climbing) shot.rise = std::min(climbing->perShot, climbing->most - shot.climb);
    mSprayShots = shot.number;
    mClimb      = shot.climb + shot.rise;
    mLastShotMs = preciseClock::nowMs();
    return shot;
}

double GunActor::climb() const {
    if (!config.climbing) return 0; // also after another gun of this player was sold for this one
    double back = (double)(preciseClock::nowMs() - mLastShotMs - config.climbing->restMs) / config.climbing->returnMs;
    return std::min(mClimb, config.climbing->most) * (1 - std::clamp(back, 0.0, 1.0));
}

int GunActor::sprayLength() const {
    constexpr int PAUSE_MS = 400;
    return preciseClock::nowMs() - mLastShotMs < PAUSE_MS ? mSprayShots : 0;
}

std::shared_ptr<GunActor> createGunActor(std::string const& id) {
    auto actor = std::make_shared<GunActor>(gunConfig(id));
    ActorManager::setActor(actor);
    return actor;
}

} // namespace xbf::game
