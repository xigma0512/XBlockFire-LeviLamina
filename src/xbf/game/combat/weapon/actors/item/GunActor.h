#pragma once

#include "xbf/game/combat/weapon/actors/Actor.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigType.h"

namespace xbf::game {

// actors/item/GunActor.ts
class GunActor : public ItemActor {
protected:
    explicit GunActor(GunConfigType const& config);
};

} // namespace xbf::game
