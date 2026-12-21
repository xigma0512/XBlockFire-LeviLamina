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

    // ---- pistols ----
    m["glock17"] = make(
        "glock17", "xblockfire:glock17", "Glock17", 0.12, GunTypeEnum::Glock17, 7, 12, 5, FireModeEnum::SemiAuto, false, 1, 3,
        {0.02, 0.2}, {0.04, 0.2}, {10, 8, 6}, {8, 7, 5}, {6, 5, 3}, 25, 0, 0.005, 0.004
    );
    m["usp_s"] = make(
        "usp_s", "xblockfire:usp_s", "USP-S", 0.12, GunTypeEnum::USPS, 7, 12, 5, FireModeEnum::SemiAuto, false, 1, 4,
        {0.02, 0.2}, {0.03, 0.2}, {13, 9, 6}, {13, 9, 6}, {12, 8, 6}, 28, 0, 0.003, 0.02
    );
    m["usp_s"].fire.silenced = true;
    m["skorpion"] = make(
        "skorpion", "xblockfire:skorpion", "Skorpion", 0.12, GunTypeEnum::Skorpion, 8, 20, 5, FireModeEnum::FullyAuto, false, 1, 2,
        {0.02, 0.2}, {0.05, 0.2}, {9, 7, 5}, {4, 3, 2}, {2, 1, 1}, 32, 0.02, 0.035, 0.01
    );
    m["deagle"] = make(
        "deagle", "xblockfire:deagle", "Deagle", 0.115, GunTypeEnum::Deagle, 9, 7, 5, FireModeEnum::SemiAuto, false, 1, 12,
        {0.04, 0.2}, {0.09, 0.2}, {28, 20, 13}, {28, 20, 13}, {28, 20, 13}, 40, 0.001, 0.01, 0.05
    );
    // ---- balanced: rifles and the machine gun ----
    m["ak47"] = make(
        "ak47", "xblockfire:ak47", "AK47", 0.1, GunTypeEnum::AK47, 15, 25, 5, FireModeEnum::FullyAuto, false, 1, 3,
        {0.02, 0.2}, {0.06, 0.2}, {20, 12, 9}, {20, 12, 9}, {17, 11, 8}, 45, 0.001, 0.03, 0.04
    );
    m["m4a4"] = make(
        "m4a4", "xblockfire:m4a4", "M4A4", 0.1, GunTypeEnum::M4A4, 15, 30, 5, FireModeEnum::FullyAuto, false, 1, 2,
        {0.02, 0.2}, {0.06, 0.2}, {11, 9, 7}, {10, 8, 6}, {9, 7, 5}, 40, 0.001, 0.025, 0.025
    );
    m["mdr"] = make(
        "mdr", "xblockfire:mdr", "MDR", 0.1, GunTypeEnum::MDR, 15, 24, 5, FireModeEnum::Burst, false, 1, 10,
        {0.02, 0.2}, {0.05, 0.2}, {15, 11, 8}, {15, 11, 8}, {14, 11, 8}, 45, 0.001, 0.02, 0.03
    );
    m["mdr"].fire.burstCount    = 3;
    m["mdr"].fire.burstInterval = 2;
    m["m249"] = make(
        "m249", "xblockfire:m249", "M249", 0.08, GunTypeEnum::M249, 24, 100, 2, FireModeEnum::FullyAuto, false, 1, 2,
        {0.03, 0.2}, {0.08, 0.2}, {14, 12, 9}, {14, 12, 9}, {12, 10, 8}, 90, 0.004, 0.045, 0.07
    );
    // ---- near ----
    m["ump45"] = make(
        "ump45", "xblockfire:ump45", "UMP45", 0.108, GunTypeEnum::UMP45, 12, 25, 5, FireModeEnum::FullyAuto, false, 1, 3,
        {0.02, 0.2}, {0.06, 0.2}, {16, 14, 10}, {8, 7, 5}, {4, 3, 2}, 45, 0.012, 0.025, 0.01
    );
    m["p90"] = make(
        "p90", "xblockfire:p90", "P90", 0.112, GunTypeEnum::P90, 12, 50, 5, FireModeEnum::FullyAuto, false, 1, 2,
        {0.02, 0.2}, {0.06, 0.2}, {11, 10, 7}, {6, 5, 4}, {3, 2, 2}, 50, 0.015, 0.022, 0.008
    );
    m["sg200"] = make(
        "sg200", "xblockfire:sg200", "SG200", 0.09, GunTypeEnum::SG200, 20, 6, 5, FireModeEnum::SemiAuto, false, 8, 16,
        {0.08, 0.2}, {0.12, 0.2}, {7, 6, 4}, {3, 2, 1}, {1, 0, 0}, 40, 0.06, 0.08, 0.04
    );
    m["sawed_off"] = make(
        "sawed_off", "xblockfire:sawed_off", "Sawed-off", 0.115, GunTypeEnum::SawedOff, 12, 2, 10, FireModeEnum::SemiAuto, false, 12, 6,
        {0.1, 0.2}, {0.15, 0.2}, {6, 5, 4}, {2, 1, 1}, {1, 0, 0}, 40, 0.13, 0.16, 0.02
    );
    // ---- far ----
    m["ssg08"] = make(
        "ssg08", "xblockfire:ssg08", "SSG 08", 0.11, GunTypeEnum::SSG08, 16, 8, 4, FireModeEnum::SemiAuto, true, 1, 24,
        {0.05, 0.2}, {0.08, 0.2}, {100, 30, 22}, {100, 36, 26}, {100, 38, 30}, 50, 0, 0.008, 0.3
    );
    m["ssg08"].fire.customScope = true;
    m["awp"] = make(
        "awp", "minecraft:spyglass", "AWP", 0.095, GunTypeEnum::AWP, 20, 5, 5, FireModeEnum::SemiAuto, true, 1, 20,
        {0.06, 0.2}, {0.1, 0.2}, {100, 58, 45}, {100, 58, 43}, {100, 58, 40}, 60, 0, 0.008, 0.5
    );
    return m;
}

} // namespace

GunConfigType const& gunConfig(std::string const& id) {
    static const std::map<std::string, GunConfigType> configs = build();
    auto it = configs.find(id);
    return it != configs.end() ? it->second : configs.at("glock17"); // ids are fixed internal constants
}

} // namespace xbf::game
