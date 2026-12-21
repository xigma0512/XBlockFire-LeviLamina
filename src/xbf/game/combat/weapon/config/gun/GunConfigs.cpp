#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"

#include <map>

namespace xbf::game {

namespace {

struct DefaultItem {
    std::string              nametag;
    std::vector<std::string> lore;
    bool                     keepOnDeath;
    ItemLockMode             lockMode;
};

DefaultItem defaultItem(std::string const& nametag) { return {nametag, {}, true, ItemLockMode::LockInSlot}; }

GunConfigType make(
    std::string id, std::string itemTypeId, std::string const& nametag, double weight, GunTypeEnum type, int raiseTime,
    int ammo, int count, FireModeEnum mode, bool releaseToFire, int spread, int rate, RecoilConfig scopeRecoil,
    RecoilConfig hipRecoil, IDamageTable near_, IDamageTable medium, IDamageTable far_, int reloadTime, double offScope,
    double offHip, double offMove
) {
    GunConfigType c{};
    auto          di = defaultItem(nametag);
    c.id             = std::move(id);
    c.itemTypeId     = std::move(itemTypeId);
    c.item           = {di.nametag, di.lore, di.keepOnDeath, di.lockMode};
    c.weight         = weight;
    c.gunTypeId      = type;
    c.raiseTime      = raiseTime;
    c.magazine       = {ammo, count};
    c.fire           = {mode, releaseToFire, spread, rate};
    c.recoil         = {scopeRecoil, hipRecoil};
    c.damage         = {near_, medium, far_};
    c.reload         = {reloadTime};
    c.offset         = {offScope, offHip, offMove};
    return c;
}

std::map<std::string, GunConfigType> build() {
    std::map<std::string, GunConfigType> m;
    // Roles (docs/CONFIGURATION.md has the times to kill). Players have 40 health; near <= 7 blocks < medium <= 20 < far.
    //   balanced : rifles hold up at every distance, no other gun does. M249: a rifle's damage for 100 rounds, but only
    //              accurate while sneaking.
    //   near     : UMP45, P90, SG200, Sawed-off, Skorpion beat a rifle up to 7 blocks and are nearly harmless past it.
    //   far      : SSG 08, AWP, Deagle, USP-S keep their damage at every distance but lose a close fight by being slow.
    // Rows: weight (movement speed), raise time, magazine, spare magazines, pellets, rate / camera shake sneaking, hip /
    // damage {head, body, legs} near, medium, far / reload time / spread sneaking, standing, added while moving.
    // Times are in ms, in steps of 10.

    // ---- pistols ----
    m["glock17"] = make(
        "glock17", "xblockfire:glock17", "Glock17", 0.12, GunTypeEnum::Glock17, 350, 15, 3, FireModeEnum::SemiAuto, false, 1, 150,
        {0.02, 0.2}, {0.04, 0.2}, {8, 6, 5}, {6, 5, 4}, {5, 4, 2}, 1250, 0, 0.004, 0.002
    );
    m["usp_s"] = make(
        "usp_s", "xblockfire:usp_s", "USP-S", 0.12, GunTypeEnum::USPS, 350, 12, 3, FireModeEnum::SemiAuto, false, 1, 200,
        {0.02, 0.2}, {0.03, 0.2}, {10, 7, 5}, {10, 7, 5}, {9, 7, 5}, 1400, 0, 0.003, 0.005
    );
    m["usp_s"].fire.silenced = true;
    m["skorpion"] = make(
        "skorpion", "xblockfire:skorpion", "Skorpion", 0.12, GunTypeEnum::Skorpion, 400, 20, 3, FireModeEnum::FullyAuto, false, 1, 100,
        {0.02, 0.2}, {0.05, 0.2}, {7, 5, 4}, {3, 2, 2}, {1, 1, 1}, 1600, 0.02, 0.028, 0.004
    );
    m["deagle"] = make(
        "deagle", "xblockfire:deagle", "Deagle", 0.115, GunTypeEnum::Deagle, 450, 7, 3, FireModeEnum::SemiAuto, false, 1, 600,
        {0.04, 0.2}, {0.09, 0.2}, {29, 19, 12}, {29, 19, 12}, {29, 19, 12}, 2000, 0.001, 0.008, 0.014
    );
    // ---- balanced: rifles and the machine gun ----
    m["ak47"] = make(
        "ak47", "xblockfire:ak47", "AK47", 0.1, GunTypeEnum::AK47, 750, 30, 3, FireModeEnum::FullyAuto, false, 1, 150,
        {0.02, 0.2}, {0.06, 0.2}, {15, 9, 7}, {15, 9, 7}, {13, 8, 6}, 2250, 0.001, 0.03, 0.04
    );
    m["m4a4"] = make(
        "m4a4", "xblockfire:m4a4", "M4A4", 0.1, GunTypeEnum::M4A4, 750, 30, 3, FireModeEnum::FullyAuto, false, 1, 100,
        {0.02, 0.2}, {0.06, 0.2}, {9, 6, 5}, {8, 6, 5}, {7, 5, 4}, 2000, 0.001, 0.025, 0.025
    );
    m["mdr"] = make(
        "mdr", "xblockfire:mdr", "MDR", 0.1, GunTypeEnum::MDR, 750, 24, 3, FireModeEnum::Burst, false, 1, 500,
        {0.02, 0.2}, {0.05, 0.2}, {12, 9, 6}, {12, 9, 6}, {11, 8, 6}, 2250, 0.001, 0.02, 0.03
    );
    m["mdr"].fire.burstCount    = 3;
    m["mdr"].fire.burstInterval = 60;
    m["m249"] = make(
        "m249", "xblockfire:m249", "M249", 0.08, GunTypeEnum::M249, 1200, 100, 2, FireModeEnum::FullyAuto, false, 1, 110,
        {0.03, 0.2}, {0.08, 0.2}, {10, 8, 6}, {10, 8, 6}, {8, 7, 5}, 4500, 0.004, 0.045, 0.07
    );
    // ---- near ----
    m["ump45"] = make(
        "ump45", "xblockfire:ump45", "UMP45", 0.108, GunTypeEnum::UMP45, 600, 25, 3, FireModeEnum::FullyAuto, false, 1, 150,
        {0.02, 0.2}, {0.06, 0.2}, {12, 11, 8}, {7, 5, 4}, {3, 2, 2}, 2250, 0.012, 0.025, 0.01
    );
    m["p90"] = make(
        "p90", "xblockfire:p90", "P90", 0.112, GunTypeEnum::P90, 600, 50, 3, FireModeEnum::FullyAuto, false, 1, 80,
        {0.02, 0.2}, {0.06, 0.2}, {9, 7, 5}, {4, 3, 2}, {2, 1, 1}, 2500, 0.015, 0.022, 0.008
    );
    m["sg200"] = make(
        "sg200", "xblockfire:sg200", "SG200", 0.1, GunTypeEnum::SG200, 1000, 6, 3, FireModeEnum::SemiAuto, false, 8, 800,
        {0.08, 0.2}, {0.12, 0.2}, {6, 5, 3}, {2, 2, 1}, {1, 0, 0}, 2000, 0.06, 0.08, 0.04
    );
    m["sg200"].fire.workedByHand = true;
    m["sawed_off"] = make(
        "sawed_off", "xblockfire:sawed_off", "Sawed-off", 0.115, GunTypeEnum::SawedOff, 600, 2, 3, FireModeEnum::SemiAuto, false, 12, 400,
        {0.1, 0.2}, {0.15, 0.2}, {5, 4, 3}, {2, 1, 1}, {1, 0, 0}, 2000, 0.13, 0.16, 0.02
    );
    // ---- far ----
    m["ssg08"] = make(
        "ssg08", "xblockfire:ssg08", "SSG 08", 0.11, GunTypeEnum::SSG08, 800, 8, 3, FireModeEnum::SemiAuto, true, 1, 1200,
        {0.05, 0.2}, {0.08, 0.2}, {100, 26, 18}, {100, 28, 20}, {100, 30, 22}, 2500, 0, 0, 0.3
    );
    m["ssg08"].fire.customScope  = true;
    m["ssg08"].fire.workedByHand = true;
    m["awp"] = make(
        "awp", "minecraft:spyglass", "AWP", 0.095, GunTypeEnum::AWP, 1000, 5, 3, FireModeEnum::SemiAuto, true, 1, 1000,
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
