#include "xbf/game/combat/Combat.h"

#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/FiringLog.h"
#include "xbf/game/combat/weapon/systems/InspectSystem.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/WallSounds.h"
#include "xbf/game/combat/weapon/systems/bullet/AimSync.h"
#include "xbf/game/combat/weapon/systems/bullet/LagCompensation.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"
#include "xbf/game/combat/weapon/systems/gun/GunFireSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunSlotGuard.h"
#include "xbf/game/combat/weapon/systems/gun/GunWeight.h"
#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/combat/weapon/systems/gun/ScopeSystem.h"
#include "xbf/game/combat/weapon/systems/gun/ViewKick.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"

namespace xbf::game::Combat {

void init(CombatRules const& rules) {
    setCombatRules(rules);
    WeaponSettings::load();
    Recoil::init();

    GrenadeBounce::init();
    GrenadeSystem::init();
    FlashGlow::init();
    LagCompensation::init();
    ViewKick::init(); // before AimSync: it needs an input before the shots that waited for it
    AimSync::init();
    ShotSpread::init();
    FiringLog::init();
    GunFireSystem::init();
    FirePrediction::init();
    GunRaiseSystem::init();
    GunReloadSystem::init();
    ScopeSystem::init();
    GunWeight::init();
    GunSlotGuard::init();
    ItemRaise::init();
    KnifeSystem::init();
    InspectSystem::init();
    WallSounds::init();
}

void shutdown() {
    WallSounds::shutdown();
    InspectSystem::shutdown();
    KnifeSystem::shutdown();
    ItemRaise::shutdown();
    GunSlotGuard::shutdown();
    GunWeight::shutdown();
    ScopeSystem::shutdown();
    GunReloadSystem::shutdown();
    GunRaiseSystem::shutdown();
    FirePrediction::shutdown();
    GunFireSystem::shutdown();
    FiringLog::shutdown();
    ShotSpread::shutdown();
    AimSync::shutdown();
    ViewKick::shutdown();
    LagCompensation::shutdown();
    FlashGlow::shutdown();
    GrenadeSystem::shutdown();
    GrenadeBounce::shutdown();
    ActorManager::clear();
}

} // namespace xbf::game::Combat
