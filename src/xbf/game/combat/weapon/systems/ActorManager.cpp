#include "xbf/game/combat/weapon/systems/ActorManager.h"

#include "xbf/game/util/Property.h"

#include <unordered_map>

namespace xbf::game::ActorManager {

namespace {
std::unordered_map<std::string, std::shared_ptr<GunActor>> gGuns;
} // namespace

void setActor(std::shared_ptr<GunActor> actor) {
    auto const& uuid = actor->uuid;
    gGuns[uuid]      = std::move(actor);
}

void removeActor(std::string const& uuid) { gGuns.erase(uuid); }

void clear(RoomId room) {
    std::erase_if(gGuns, [room](auto const& entry) { return entry.second->room == room; });
}

void clear() { gGuns.clear(); }

std::shared_ptr<GunActor> getActor(ItemStack const& item) {
    auto id = prop::itemUuid(item);
    if (!id) return nullptr;
    auto it = gGuns.find(*id);
    return it == gGuns.end() ? nullptr : it->second;
}

} // namespace xbf::game::ActorManager
