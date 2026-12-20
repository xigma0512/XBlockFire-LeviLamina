#include "xbf/game/combat/weapon/actors/Actor.h"

#include "xbf/game/combat/weapon/components/ItemComponent.h"
#include "xbf/game/util/Common.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

ActorBase::ActorBase(std::string typeId) : typeId(std::move(typeId)), uuid(randomUUID()) {}

void ItemActor::finalizeItem() {
    if (auto* itemComp = getComponent<ItemComponent>()) {
        xbf::setNameTag(item, itemComp->nametag);
        xbf::setLore(item, itemComp->lore.value_or(std::vector<std::string>{}));
        xbf::setKeepOnDeath(item, itemComp->keepOnDeath);
        xbf::setLockMode(item, itemComp->lockMode);
        // canDestroy / canPlaceOn: never configured, not supported by the platform layer.
    }
    // The uuid is written last so no later item mutation can drop it.
    prop::setItemUuid(item, uuid);
}

} // namespace xbf::game
