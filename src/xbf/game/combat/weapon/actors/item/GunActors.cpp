#include "xbf/game/combat/weapon/actors/item/GunActors.h"

namespace xbf::game {

#define XBF_GUN_CLONE(ClassName) \
    std::shared_ptr<ItemActor> ClassName::clone() const { return createGunActor<ClassName>(); }

XBF_GUN_CLONE(AK47)
XBF_GUN_CLONE(AWP)
XBF_GUN_CLONE(Deagle)
XBF_GUN_CLONE(Glock17)
XBF_GUN_CLONE(M4A4)
XBF_GUN_CLONE(P90)
XBF_GUN_CLONE(SG200)

#undef XBF_GUN_CLONE

std::shared_ptr<ItemActor> createGunActorById(std::string const& id) {
    if (id == "ak47") return createGunActor<AK47>();
    if (id == "awp") return createGunActor<AWP>();
    if (id == "deagle") return createGunActor<Deagle>();
    if (id == "glock17") return createGunActor<Glock17>();
    if (id == "m4a4") return createGunActor<M4A4>();
    if (id == "p90") return createGunActor<P90>();
    if (id == "sg200") return createGunActor<SG200>();
    return nullptr;
}

} // namespace xbf::game
