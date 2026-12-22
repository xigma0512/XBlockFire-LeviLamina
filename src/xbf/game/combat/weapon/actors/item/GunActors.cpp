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
XBF_GUN_CLONE(UMP45)
XBF_GUN_CLONE(Skorpion)
XBF_GUN_CLONE(MDR)
XBF_GUN_CLONE(M249)
XBF_GUN_CLONE(SSG08)
XBF_GUN_CLONE(SawedOff)
XBF_GUN_CLONE(USPS)

#undef XBF_GUN_CLONE

} // namespace xbf::game
