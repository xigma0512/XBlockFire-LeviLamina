#pragma once

#include "xbf/game/combat/weapon/actors/Actor.h"

#include <memory>
#include <string>

namespace xbf::game {

// Registry of entity actors (by entity id) and item actors (by `item:uuid`).
namespace ActorManager {

// Subscribes actorRemoved (drops an entity actor 2 ticks after its entity disappeared).
void init();
void shutdown();

void setActor(ActorId entityId, std::shared_ptr<EntityActor> actor);
// Registers the item actor under its uuid (the actor's ItemStack already carries the `item:uuid` tag).
void setActor(std::shared_ptr<ItemActor> actor);

// Forgets every item actor: the items must be gone too.
void clearItemActors();

// Removes the actor with this uuid from both registries.
bool removeActor(std::string const& uuid);

std::shared_ptr<ItemActor>   getActor(ItemStack const& item); // nullptr when not an actor item
std::shared_ptr<EntityActor> getActor(ActorId entityId);

} // namespace ActorManager

} // namespace xbf::game
