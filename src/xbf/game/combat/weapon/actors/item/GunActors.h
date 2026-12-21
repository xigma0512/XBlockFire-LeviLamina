#pragma once

#include "xbf/game/combat/weapon/actors/item/GunActor.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"

namespace xbf::game {

// actors/item/*.ts: the gun actors (one tiny class each in the original, grouped in this header). Create instances with createGunActor<T>() so they are registered with the ActorManager
// (the TS constructor did that implicitly); clone() does it as well.
#define XBF_GUN_ACTOR(ClassName, ConfigId)                                                            \
    class ClassName : public GunActor {                                                               \
    public:                                                                                           \
        ClassName() : GunActor(gunConfig(ConfigId)) {}                                                \
        std::shared_ptr<ItemActor> clone() const override;                                            \
    };

XBF_GUN_ACTOR(AK47, "ak47")
XBF_GUN_ACTOR(AWP, "awp")
XBF_GUN_ACTOR(Deagle, "deagle")
XBF_GUN_ACTOR(Glock17, "glock17")
XBF_GUN_ACTOR(M4A4, "m4a4")
XBF_GUN_ACTOR(P90, "p90")
XBF_GUN_ACTOR(SG200, "sg200")
XBF_GUN_ACTOR(UMP45, "ump45")
XBF_GUN_ACTOR(Skorpion, "skorpion")
XBF_GUN_ACTOR(MDR, "mdr")
XBF_GUN_ACTOR(M249, "m249")
XBF_GUN_ACTOR(SSG08, "ssg08")
XBF_GUN_ACTOR(SawedOff, "sawed_off")
XBF_GUN_ACTOR(USPS, "usp_s")

#undef XBF_GUN_ACTOR

// `new T()` + ActorManager registration.
template <class T>
std::shared_ptr<T> createGunActor() {
    auto actor = std::make_shared<T>();
    ActorManager::setActor(actor);
    return actor;
}

// Shop/loadout helper: gun actor by shop product id ("glock17", "ak47", ...). nullptr for unknown ids.
std::shared_ptr<ItemActor> createGunActorById(std::string const& id);

} // namespace xbf::game
