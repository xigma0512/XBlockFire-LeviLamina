#pragma once

#include "xbf/game/combat/weapon/WeaponTypes.h"

#include <optional>
#include <string>

namespace xbf::game {

struct RecoilConfig {
    double level;
    double duration;
};

// Automatic guns and pistols: the first shot goes to the crosshair, whatever the shooter does on the ground, and the following
// ones astray more and more, into a fan that opens upwards. The camera shakes as far as the fan is open, at least
// half as far as when it is open (GunAnimations.cpp).
struct SprayFan {
    int    shots;                // until it is open
    double most;                 // degrees from the crosshair to the edge, when open
    double random;               // radians, on top and in every direction, when open
    double randomSneaking;
    double sneaking      = 0.6;  // share of the fan when crouching
    double shake         = 0.03; // when open; guns with a higher rate need less, their shakes add up
    double shakeSneaking = 0.01;
    double inAir         = 0.10; // radians, at least, on top of the fan
    int    restMs        = 200;  // after the last shot it stays this long; automatic guns: longer than the time from shot to shot
    int    coolMs        = 300;  // and then closes, in this time when it was open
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
        double       walkWhenHeld  = 1;     // share of the walking speed while the trigger is held: movement_modifier of the behavior pack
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
    std::optional<SprayFan> sprayFan; // takes the place of `offset` and the level of `recoil`
};

} // namespace xbf::game
