#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"

#include <map>

namespace xbf::game {

namespace {

GunConfigType make(
    std::string id, std::string itemTypeId, std::string nametag, double weight, int raiseTime,
    int ammo, int count, FireModeEnum mode, bool releaseToFire, int spread, int rate, RecoilConfig scopeRecoil,
    RecoilConfig hipRecoil, IDamageTable near_, IDamageTable medium, IDamageTable far_, int reloadTime, double offScope,
    double offHip, double offMove
) {
    GunConfigType c{};
    c.id         = std::move(id);
    c.itemTypeId = std::move(itemTypeId);
    c.nametag    = std::move(nametag);
    c.weight     = weight;
    c.raiseTime  = raiseTime;
    c.reloadTime = reloadTime;
    c.magazine   = {ammo, count};
    c.fire       = {mode, releaseToFire, spread, rate};
    c.recoil     = {scopeRecoil, hipRecoil};
    c.damage     = {near_, medium, far_};
    c.offset     = {offScope, offHip, offMove};
    return c;
}

std::map<std::string, GunConfigType> build() {
    std::map<std::string, GunConfigType> m;
    // Roles (docs/CONFIGURATION.md has the times to kill). Players have 40 health; near <= 7 blocks < medium <= 20 < far.
    //   balanced : rifles hold up at every distance, no other gun does. M249: a rifle's damage for 100 rounds, but never
    //              accurate, sneaking hardly helps.
    //   near     : UMP45, P90, SG200, Sawed-off beat a rifle up to 7 blocks and are weak past it. From behind cover the
    //              SG200 still kills at medium distance. Skorpion: a cheap automatic sidearm for the same range.
    //   far      : SSG 08, AWP keep their damage at every distance but lose a close fight by being slow.
    //   pistols  : lose damage with the distance. Head shots of the Deagle to kill, near / medium / far: 2 / 2 / 3
    //              without armor, 2 / 3 / 4 through light, 3 / 3 / 4 through heavy armor.
    // Armor rounds every bullet up, so one point of damage can cost or save a whole shot: check the shots to kill.
    // Rows: weight (movement speed), raise time, magazine, spare magazines, pellets, rate / camera shake sneaking, hip /
    // damage {head, body, legs} near, medium, far / reload time / spread sneaking, standing, added while moving.
    // Times are in ms, in steps of 10.

    // ---- pistols ----
    m["glock17"] = make(
        "glock17", "xblockfire:glock17", "Glock17", 0.12, 350, 15, 3, FireModeEnum::SemiAuto, false, 1, 80,
        {0.02, 0.2}, {0.04, 0.2}, {8, 6, 5}, {6, 5, 4}, {5, 4, 2}, 1250, 0, 0.004, 0.002
    );
    // Clicked faster than it settles, a pistol scatters more and more: a shot opens the fan by 1 / shots, and it closes by
    // (pause - restMs) / coolMs. Accurate for ever: one shot in 350 ms (Glock17), 330 ms (USP-S), 450 ms (Deagle).
    // The Deagle opens at once: a second shot that does not wait goes far off, crouching hardly helps.
    // The fire rate is that of the finger, it only stops what is faster than clicking.
    m["glock17"].sprayFan = SprayFan{.shots = 4, .most = 4.0, .random = 0.012, .randomSneaking = 0.008, .restMs = 150, .coolMs = 800};
    m["usp_s"] = make(
        "usp_s", "xblockfire:usp_s", "USP-S", 0.12, 350, 12, 3, FireModeEnum::SemiAuto, false, 1, 80,
        {0.02, 0.2}, {0.03, 0.2}, {10, 7, 5}, {8, 6, 4}, {6, 5, 3}, 1400, 0, 0.003, 0.005
    );
    m["usp_s"].sprayFan = SprayFan{.shots = 5, .most = 3.0, .random = 0.008, .randomSneaking = 0.005, .shake = 0.025, .restMs = 150, .coolMs = 900};
    m["usp_s"].fire.silenced = true;
    m["skorpion"] = make(
        "skorpion", "xblockfire:skorpion", "Skorpion", 0.12, 400, 20, 3, FireModeEnum::FullyAuto, false, 1, 120,
        {0.02, 0.2}, {0.05, 0.2}, {8, 7, 5}, {4, 3, 2}, {2, 1, 1}, 1600, 0.02, 0.028, 0.004
    );
    m["skorpion"].fire.walkWhenHeld = 0.90;
    m["skorpion"].sprayFan = SprayFan{.shots = 5, .most = 3.5, .random = 0.020, .randomSneaking = 0.016, .shake = 0.027};
    m["deagle"] = make(
        "deagle", "xblockfire:deagle", "Deagle", 0.115, 450, 7, 3, FireModeEnum::SemiAuto, false, 1, 180,
        {0.04, 0.2}, {0.09, 0.2}, {29, 14, 10}, {22, 12, 9}, {15, 10, 7}, 2000, 0.001, 0.008, 0.014
    );
    m["deagle"].sprayFan = SprayFan{.shots = 1, .most = 16.0, .random = 0.080, .randomSneaking = 0.070, .sneaking = 0.9, .shake = 0.05, .shakeSneaking = 0.02, .restMs = 150, .coolMs = 300};
    // ---- balanced: rifles and the machine gun ----
    m["ak47"] = make(
        "ak47", "xblockfire:ak47", "AK47", 0.1, 750, 30, 3, FireModeEnum::FullyAuto, false, 1, 150,
        {0.02, 0.2}, {0.06, 0.2}, {15, 9, 7}, {15, 9, 7}, {13, 8, 6}, 2250, 0.001, 0.03, 0.04
    );
    m["ak47"].fire.walkWhenHeld = 0.75;
    m["ak47"].sprayFan = SprayFan{.shots = 7, .most = 3.5, .random = 0.008, .randomSneaking = 0.004};
    m["m4a4"] = make(
        "m4a4", "xblockfire:m4a4", "M4A4", 0.1, 750, 30, 3, FireModeEnum::FullyAuto, false, 1, 120,
        {0.02, 0.2}, {0.06, 0.2}, {11, 7, 6}, {10, 7, 5}, {9, 6, 5}, 2000, 0.001, 0.025, 0.025
    );
    m["m4a4"].fire.walkWhenHeld = 0.80;
    m["m4a4"].sprayFan = SprayFan{.shots = 8, .most = 3.0, .random = 0.007, .randomSneaking = 0.0035, .shake = 0.025};
    m["mdr"] = make(
        "mdr", "xblockfire:mdr", "MDR", 0.1, 750, 24, 3, FireModeEnum::Burst, false, 1, 350,
        {0.02, 0.2}, {0.05, 0.2}, {10, 7, 5}, {10, 7, 5}, {9, 6, 5}, 2250, 0.001, 0.02, 0.03
    );
    // It must not close from burst to burst when clicked fast: there are 230 ms between them at least.
    m["mdr"].sprayFan = SprayFan{.shots = 5, .most = 2.5, .random = 0.006, .randomSneaking = 0.003, .shake = 0.025, .restMs = 300};
    m["mdr"].fire.burstCount    = 3;
    m["mdr"].fire.burstInterval = 60;
    m["m249"] = make(
        "m249", "xblockfire:m249", "M249", 0.08, 1200, 100, 2, FireModeEnum::FullyAuto, false, 1, 110,
        {0.03, 0.2}, {0.08, 0.2}, {10, 8, 6}, {10, 8, 6}, {8, 7, 5}, 4500, 0.04, 0.045, 0.07
    );
    m["m249"].fire.walkWhenHeld = 0.60;
    m["m249"].sprayFan = SprayFan{.shots = 7, .most = 4.5, .random = 0.025, .randomSneaking = 0.020, .sneaking = 0.85, .shake = 0.023, .shakeSneaking = 0.015};
    // ---- near ----
    m["ump45"] = make(
        "ump45", "xblockfire:ump45", "UMP45", 0.108, 600, 25, 3, FireModeEnum::FullyAuto, false, 1, 140,
        {0.02, 0.2}, {0.06, 0.2}, {14, 12, 9}, {8, 6, 4}, {5, 4, 3}, 2250, 0.012, 0.025, 0.01
    );
    m["ump45"].fire.walkWhenHeld = 0.85;
    m["ump45"].sprayFan = SprayFan{.shots = 5, .most = 2.5, .random = 0.020, .randomSneaking = 0.014};
    m["p90"] = make(
        "p90", "xblockfire:p90", "P90", 0.112, 600, 50, 3, FireModeEnum::FullyAuto, false, 1, 80,
        {0.02, 0.2}, {0.06, 0.2}, {10, 7, 5}, {6, 4, 3}, {4, 3, 2}, 2500, 0.015, 0.022, 0.008
    );
    m["p90"].fire.walkWhenHeld = 0.90;
    m["p90"].sprayFan = SprayFan{.shots = 6, .most = 3.0, .random = 0.020, .randomSneaking = 0.014, .shake = 0.018, .shakeSneaking = 0.007};
    m["sg200"] = make(
        "sg200", "xblockfire:sg200", "SG200", 0.1, 750, 6, 3, FireModeEnum::SemiAuto, false, 8, 800,
        {0.08, 0.2}, {0.12, 0.2}, {10, 9, 6}, {5, 4, 3}, {1, 1, 1}, 2000, 0.0375, 0.05, 0.025
    );
    m["sg200"].fire.workedByHand = true;
    m["sawed_off"] = make(
        "sawed_off", "xblockfire:sawed_off", "Sawed-off", 0.115, 600, 2, 3, FireModeEnum::SemiAuto, false, 12, 300,
        {0.1, 0.2}, {0.15, 0.2}, {6, 5, 4}, {2, 1, 1}, {1, 0, 0}, 2000, 0.114, 0.14, 0.0175
    );
    // ---- far ----
    m["ssg08"] = make(
        "ssg08", "xblockfire:ssg08", "SSG 08", 0.11, 800, 8, 3, FireModeEnum::SemiAuto, true, 1, 900,
        {0.05, 0.2}, {0.08, 0.2}, {100, 26, 18}, {100, 28, 20}, {100, 30, 22}, 2500, 0, 0, 0.3
    );
    m["ssg08"].fire.customScope  = true;
    m["ssg08"].fire.workedByHand = true;
    m["awp"] = make(
        "awp", "minecraft:spyglass", "AWP", 0.095, 1000, 5, 3, FireModeEnum::SemiAuto, true, 1, 1000,
        {0.06, 0.2}, {0.1, 0.2}, {100, 58, 45}, {100, 58, 43}, {100, 58, 40}, 3000, 0, 0, 0.5
    );
    m["awp"].fire.workedByHand = true;

    return m;
}

} // namespace

GunConfigType const& gunConfig(std::string const& id) {
    static const std::map<std::string, GunConfigType> configs = build();
    auto it = configs.find(id);
    return it != configs.end() ? it->second : configs.at("glock17"); // ids are fixed internal constants
}

} // namespace xbf::game
