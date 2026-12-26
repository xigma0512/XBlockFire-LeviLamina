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

GunActor::SprayShot GunActor::nextShot() const {
    constexpr int PAUSE_MS = 400;
    auto          pause    = preciseClock::nowMs() - mLastShotMs;
    SprayShot     shot{pause < PAUSE_MS ? mSprayShots + 1 : 1, 0};
    if (auto const& fan = config.sprayFan)
        shot.heat = std::clamp(mHeat - std::max(0.0, (double)(pause - fan->restMs) / fan->coolMs), 0.0, 1.0);
    return shot;
}

GunActor::SprayShot GunActor::countShot() {
    auto shot   = nextShot();
    mSprayShots = shot.number;
    mHeat       = config.sprayFan ? std::min(1.0, shot.heat + 1.0 / config.sprayFan->shots) : 0;
    mLastShotMs = preciseClock::nowMs();
    return shot;
}

std::shared_ptr<GunActor> createGunActor(std::string const& id) {
    auto actor = std::make_shared<GunActor>(gunConfig(id));
    ActorManager::setActor(actor);
    return actor;
}

} // namespace xbf::game
