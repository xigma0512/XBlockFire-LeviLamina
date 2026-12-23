#pragma once

#include "xbf/game/combat/weapon/GunActor.h"

#include <memory>
#include <string>

namespace xbf::game {

// Every gun there is, by the `item:uuid` of its item.
namespace ActorManager {

void setActor(std::shared_ptr<GunActor> actor);
void removeActor(std::string const& uuid);
// Forgets every gun: the items must be gone too.
void clear();

std::shared_ptr<GunActor> getActor(ItemStack const& item); // nullptr when the item is not a gun

} // namespace ActorManager

} // namespace xbf::game
