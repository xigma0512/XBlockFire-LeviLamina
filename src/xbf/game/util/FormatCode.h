#pragma once

#include <string>
#include <string_view>

namespace xbf::game {

// utils/FormatCode.ts. NOTE: Underline and MaterialRedstone are both "§m" in the original (kept).
namespace FC {
inline constexpr const char* Black             = "§0";
inline constexpr const char* DarkBlue          = "§1";
inline constexpr const char* DarkGreen         = "§2";
inline constexpr const char* DarkAqua          = "§3";
inline constexpr const char* DarkRed           = "§4";
inline constexpr const char* DarkPurple        = "§5";
inline constexpr const char* Gold              = "§6";
inline constexpr const char* Gray              = "§7";
inline constexpr const char* DarkGray          = "§8";
inline constexpr const char* Blue              = "§9";
inline constexpr const char* Green             = "§a";
inline constexpr const char* Aqua              = "§b";
inline constexpr const char* Red               = "§c";
inline constexpr const char* LightPurple       = "§d";
inline constexpr const char* Yellow            = "§e";
inline constexpr const char* White             = "§f";
inline constexpr const char* MinecoinGold      = "§g";
inline constexpr const char* MaterialQuartz    = "§h";
inline constexpr const char* MaterialIron      = "§i";
inline constexpr const char* MaterialNetherite = "§j";
inline constexpr const char* MaterialRedstone  = "§m";
inline constexpr const char* MaterialCopper    = "§n";
inline constexpr const char* MaterialGold      = "§p";
inline constexpr const char* MaterialEmerald   = "§q";
inline constexpr const char* MaterialDiamond   = "§s";
inline constexpr const char* MaterialLapis     = "§t";
inline constexpr const char* MaterialAmethyst  = "§u";

inline constexpr const char* Obfuscated = "§k";
inline constexpr const char* Bold       = "§l";
inline constexpr const char* Underline  = "§m";
inline constexpr const char* Italic     = "§o";
inline constexpr const char* Reset      = "§r";
} // namespace FC

// Convenience string concatenation: cat(FC::Green, FC::Bold, "text", someStdString).
template <class... Args>
std::string cat(Args const&... args) {
    std::string out;
    (out.append(std::string_view(args)), ...);
    return out;
}

} // namespace xbf::game
