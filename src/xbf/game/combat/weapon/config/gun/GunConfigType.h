#pragma once

#include "xbf/game/combat/weapon/WeaponTypes.h"

#include <optional>
#include <string>

namespace xbf::game {

struct RecoilConfig {
    double level;
    double duration;
};

// Prototype: the spread depends on the trigger instead of on the feet. The same standing, crouching and walking.
struct TriggerSpread { // radians
    double accurate;
    double wide;
    double inAir;
    int    accurateShots = 0; // of a spray, wide after them; 0: no limit
    int    scopeTime     = 0; // ms the scope must have been open, wide before
};

// Prototype: the shots of a spray go astray more and more, into a fan that opens upwards from the crosshair (Recoil.h). Stands
// in for accurate, wide and accurateShots of the TriggerSpread.
struct SprayFan {
    int    shots;          // from the first, which has no fan, to the widest
    double most;           // degrees from the crosshair to the edge, at the widest
    double random;         // radians, in every direction, at the widest. The first shot has none: it goes to the crosshair
    double randomSneaking;
    double sneaking = 0.6; // share of the fan when crouching
    double shake         = 0.03; // of the camera, at the widest; none at the first shot
    double shakeSneaking = 0.01;
    int    restMs   = 200; // after the last shot it stays this long; longer than the time from shot to shot
    int    coolMs   = 300; // and then closes, in this time from the widest
};

struct GunConfigType {
    std::string id;
    std::string itemTypeId;
    std::string nametag;
    double      weight;     // movement speed with it in the hand
    int         raiseTime;  // ms, like every time below; steps of 10 ms (PreciseClock.h)
    int         reloadTime;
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
        bool         workedByHand  = false; // bolt or pump action: heard after each shot (GunAnimations::playGunBoltAnimation)
    } fire;
    struct {
        RecoilConfig scope;
        RecoilConfig hipfire;
    } recoil;
    struct {
        IDamageTable near;
        IDamageTable medium;
        IDamageTable far;

        [[nodiscard]] IDamageTable const& at(DamageDistanceType distance) const {
            switch (distance) {
            case DamageDistanceType::Near: return near;
            case DamageDistanceType::Medium: return medium;
            default: return far;
            }
        }
    } damage;
    struct { // spread
        double scope;
        double hipfire;
        double movement;
    } offset;
    std::optional<TriggerSpread> triggerSpread; // takes the place of `offset`
    std::optional<SprayFan>      sprayFan;
};

} // namespace xbf::game
