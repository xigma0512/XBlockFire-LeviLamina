#pragma once

namespace xbf::game {

// modules/combat/weapon/WeaponEnum.ts (the first values match the TS const enums).
enum class FireModeEnum : int {
    FullyAuto = 0, // 'Fully-Auto'
    SemiAuto  = 1, // 'Semi-Auto'
    Burst     = 2, // a fixed number of shots per press
};

enum class GunTypeEnum : int {
    AWP     = 0,
    AK47    = 1,
    M4A4    = 2,
    SG200   = 3,
    P90     = 4,
    Glock17 = 5,
    Deagle  = 6,
    UMP45    = 7,
    Skorpion = 8,
    MDR      = 9,
    M249     = 10,
    SSG08    = 11,
    SawedOff = 12,
    USPS     = 13,
};

enum class GrenadeTypeEnum : int {
    Flashbang         = 0,
    SmokeGrenade      = 1,
    Fragmentation     = 2,
    IncendiaryGrenade = 3,
};

} // namespace xbf::game
