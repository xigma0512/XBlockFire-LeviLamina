#include "xbf/game/combat/weapon/GunActor.h"

#include "xbf/api/Items.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/util/Common.h"
#include "xbf/game/util/Property.h"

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

std::shared_ptr<GunActor> createGunActor(std::string const& id) {
    auto actor = std::make_shared<GunActor>(gunConfig(id));
    ActorManager::setActor(actor);
    return actor;
}

} // namespace xbf::game
