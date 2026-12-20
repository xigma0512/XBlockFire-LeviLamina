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
    // ---- pistol ----
    m["glock17"] = make(
        "glock17", "xblockfire:glock17", "Glock17", 0.12, GunTypeEnum::Glock17, 7, 12, 5, FireModeEnum::SemiAuto, false, 1, 3,
        {0.02, 0.2}, {0.04, 0.2}, {10, 8, 6}, {8, 7, 5}, {6, 5, 3}, 25, 0, 0.005, 0.004
    );
    m["deagle"] = make(
        "deagle", "xblockfire:deagle", "Deagle", 0.12, GunTypeEnum::Deagle, 8, 7, 5, FireModeEnum::SemiAuto, false, 1, 5,
        {0.02, 0.2}, {0.06, 0.2}, {16, 13, 10}, {14, 11, 9}, {11, 9, 7}, 36, 0.001, 0.008, 0.012
    );
    // ---- assault ----
    m["ak47"] = make(
        "ak47", "xblockfire:ak47", "AK47", 0.1, GunTypeEnum::AK47, 15, 25, 5, FireModeEnum::FullyAuto, false, 1, 3,
        {0.02, 0.2}, {0.06, 0.2}, {12, 10, 8}, {11, 9, 7}, {9, 8, 6}, 45, 0.001, 0.035, 0.04
    );
    m["m4a4"] = make(
        "m4a4", "xblockfire:m4a4", "M4A4", 0.1, GunTypeEnum::M4A4, 15, 30, 5, FireModeEnum::FullyAuto, false, 1, 2,
        {0.02, 0.2}, {0.06, 0.2}, {11, 9, 7}, {10, 8, 6}, {8, 7, 5}, 40, 0.001, 0.025, 0.025
    );
    // ---- sniper ----
    m["awp"] = make(
        "awp", "minecraft:spyglass", "AWP", 0.095, GunTypeEnum::AWP, 20, 5, 5, FireModeEnum::SemiAuto, true, 1, 20,
        {0.06, 0.2}, {0.1, 0.2}, {100, 58, 45}, {100, 58, 43}, {100, 58, 40}, 60, 0, 0.008, 0.5
    );
    // ---- machine gun ----
    m["p90"] = make(
        "p90", "xblockfire:p90", "P90", 0.11, GunTypeEnum::P90, 12, 50, 5, FireModeEnum::FullyAuto, false, 1, 2,
        {0.02, 0.2}, {0.06, 0.2}, {7, 6, 5}, {5, 5, 4}, {3, 3, 2}, 50, 0.008, 0.02, 0.008
    );
    // ---- shotgun ----
    m["sg200"] = make(
        "sg200", "xblockfire:sg200", "SG200", 0.09, GunTypeEnum::SG200, 20, 6, 5, FireModeEnum::SemiAuto, false, 8, 20,
        {0.08, 0.2}, {0.12, 0.2}, {5, 4, 3}, {3, 2, 1}, {1, 1, 0}, 40, 0.05, 0.09, 0.06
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
