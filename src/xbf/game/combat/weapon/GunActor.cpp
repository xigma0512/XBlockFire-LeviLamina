#include "xbf/game/combat/weapon/GunActor.h"

#include "xbf/api/Items.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/util/Common.h"
#include "xbf/game/util/Property.h"

#include <algorithm>

namespace xbf::game {

GunActor::GunActor(GunConfigType const& config, RoomId room)
: config(config),
  uuid(randomUUID()),
  room(room),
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

double GunActor::heat() const {
    auto const& fan = config.sprayFan;
    if (!fan) return 0;
    double rested = (double)(preciseClock::nowMs() - mLastShotMs - fan->restMs);
    return std::clamp(mHeat - std::max(0.0, rested / fan->coolMs), 0.0, 1.0);
}

double GunActor::countShot() {
    double now  = heat();
    mHeat       = config.sprayFan ? std::min(1.0, now + 1.0 / config.sprayFan->shots) : 0;
    mLastShotMs = preciseClock::nowMs();
    return now;
}

std::shared_ptr<GunActor> createGunActor(std::string const& id, RoomId room) {
    auto actor = std::make_shared<GunActor>(gunConfig(id), room);
    ActorManager::setActor(actor);
    return actor;
}

} // namespace xbf::game
