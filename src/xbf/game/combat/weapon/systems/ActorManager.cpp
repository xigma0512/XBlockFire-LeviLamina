#include "xbf/game/combat/weapon/systems/ActorManager.h"

#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <unordered_map>

namespace xbf::game::ActorManager {

namespace {
std::unordered_map<ActorId, std::shared_ptr<EntityActor>>     gEntities;
std::unordered_map<std::string, std::shared_ptr<ItemActor>>   gItems;
Subs                                                          gSubs;
} // namespace

void init() {
    // world.beforeEvents.entityRemove -> runTimeout(2): forget the actor of a removed entity.
    gSubs.add(events::actorRemoved(), [](ActorId id, std::string const&) {
        scheduler().runTimeout(
            [id] {
                auto it = gEntities.find(id);
                if (it == gEntities.end()) return;
                std::string uuid = it->second->uuid;
                removeActor(uuid);
            },
            2
        );
    });
}

void shutdown() {
    gSubs.clear();
    gEntities.clear();
    gItems.clear();
}

void setActor(ActorId entityId, std::shared_ptr<EntityActor> actor) { gEntities[entityId] = std::move(actor); }

void setActor(std::shared_ptr<ItemActor> actor) {
    std::string uuid = actor->uuid;
    gItems[uuid]     = std::move(actor);
}

bool removeActor(std::string const& uuid) {
    for (auto it = gEntities.begin(); it != gEntities.end();) {
        if (it->second->uuid == uuid) it = gEntities.erase(it);
        else ++it;
    }
    gItems.erase(uuid);
    return true;
}

bool isActor(ItemStack const& item) { return getActor(item) != nullptr; }

std::shared_ptr<ItemActor> getActor(ItemStack const& item) {
    auto id = prop::itemUuid(item);
    if (!id) return nullptr;
    auto it = gItems.find(*id);
    return it == gItems.end() ? nullptr : it->second;
}

bool isActor(ActorId entityId) { return gEntities.contains(entityId); }

std::shared_ptr<EntityActor> getActor(ActorId entityId) {
    auto it = gEntities.find(entityId);
    return it == gEntities.end() ? nullptr : it->second;
}

} // namespace xbf::game::ActorManager
