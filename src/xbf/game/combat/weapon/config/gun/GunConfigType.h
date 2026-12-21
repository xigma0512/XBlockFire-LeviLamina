#pragma once

#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/Component.h"

#include "mc/world/item/ItemLockMode.h"

#include <array>
#include <string>
#include <vector>

namespace xbf::game {

// config/gun/GunConfigType.ts
struct RecoilConfig {
    double level;
    double duration;
};

struct GunConfigType {
    std::string id;
    std::string itemTypeId;
    struct {
        std::string              nametag;
        std::vector<std::string> lore;
        bool                     keepOnDeath;
        ItemLockMode             lockMode;
    } item;
    double       weight;
    GunTypeEnum  gunTypeId;
    int          raiseTime; // ms, like every time below; steps of 10 ms (PreciseClock.h)
    struct {
        int ammo;
        int count;
    } magazine;
    struct {
        FireModeEnum mode;
        bool         releaseToFire;
        int          bulletSpread;
        int          rate;
        int          burstCount    = 1; // Burst mode: shots per press, `burstInterval` ms apart
        int          burstInterval = 0;
        bool         silenced      = false; // quiet shot, no tracer
        bool         customScope   = false; // zoom and overlay by ScopeSystem (the AWP has the vanilla spyglass's)
    bool workedByHand = false; // bolt or pump action: heard after each shot (GunAnimations::playGunBoltAnimation)
    } fire;
    struct {
        RecoilConfig scope;
        RecoilConfig hipfire;
    } recoil;
    struct {
        IDamageTable near;
        IDamageTable medium;
        IDamageTable far;
    } damage;
    struct {
        int time;
    } reload;
    struct {
        double scope;
        double hipfire;
        double movement;
    } offset;
};

// REQUIRED_GUN_COMPONENTS (declared in the original, never validated).
inline constexpr std::array<ComponentId, 10> REQUIRED_GUN_COMPONENTS = {
    ComponentId::Item,    ComponentId::ItemWeight, ComponentId::Gun,       ComponentId::GunRaise,  ComponentId::GunMagazine,
    ComponentId::GunFire, ComponentId::GunRecoil,  ComponentId::GunDamage, ComponentId::GunReload, ComponentId::GunOffset,
};

} // namespace xbf::game
