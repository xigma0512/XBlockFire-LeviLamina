#pragma once

#include "xbf/game/combat/weapon/actors/Actor.h"

#include <memory>
#include <string>

namespace xbf::game {

// systems/ActorManager.ts: registry of entity actors (by entity id) and item actors (by `item:uuid`).
namespace ActorManager {

// Subscribes actorRemoved (drops an entity actor 2 ticks after its entity disappeared).
void init();
void shutdown();

void setActor(ActorId entityId, std::shared_ptr<EntityActor> actor);
// Registers the item actor under its uuid (the actor's ItemStack already carries the `item:uuid` tag).
void setActor(std::shared_ptr<ItemActor> actor);

// Removes the actor with this uuid from both registries.
bool removeActor(std::string const& uuid);

bool                       isActor(ItemStack const& item);
std::shared_ptr<ItemActor> getActor(ItemStack const& item); // nullptr when not an actor item

bool                         isActor(ActorId entityId);
std::shared_ptr<EntityActor> getActor(ActorId entityId);

} // namespace ActorManager

} // namespace xbf::game
