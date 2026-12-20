#pragma once

namespace xbf::game::Config {

// settings/config.ts
namespace game {
inline constexpr int         AUTO_START_MIN_PLAYER = 10;
inline constexpr const char* LANGUAGE              = "zh_TW";
inline constexpr bool        DEBUG                 = true;
} // namespace game

namespace uncommon_items {
struct Location {
    int x, y, z;
};
inline constexpr Location CONTAINER_LOCATION{155, 123, -2};

// Slot index of each armor item inside the container.
enum class Item : int {
    defender_helmet     = 0,
    defender_chestplate = 1,
    defender_leggings   = 2,
    defender_boots      = 3,

    attacker_helmet     = 4,
    attacker_chestplate = 5,
    attacker_leggings   = 6,
    attacker_boots      = 7,
};
} // namespace uncommon_items

} // namespace xbf::game::Config
