#pragma once

namespace xbf::game {

// Identifiers of the behavior pack and of vanilla that more than one file needs. Guns: GunConfigs.cpp, throwables:
// ShopCatalog.cpp.
namespace ItemIds {
inline constexpr char const* C4        = "xblockfire:c4";
inline constexpr char const* Defuser   = "xblockfire:defuser";
inline constexpr char const* Knife     = "xblockfire:knife";  // hotbar slot 2 in every mode
inline constexpr char const* Shop      = "minecraft:feather"; // opens the shop
inline constexpr char const* LobbyMenu = "minecraft:compass"; // opens the game menu
inline constexpr char const* AdminMenu = "minecraft:clock";   // opens the admin menu
inline constexpr char const* MapVote   = "minecraft:paper";       // after a match: opens the vote again
inline constexpr char const* EmptyHand = "xblockfire:empty_hand"; // looks like nothing, but the client reports the use button
} // namespace ItemIds

namespace EntityIds {
inline constexpr char const* DroppedC4 = "xblockfire:dropped_c4";
inline constexpr char const* PlantedC4 = "xblockfire:planted_c4";
} // namespace EntityIds

} // namespace xbf::game
