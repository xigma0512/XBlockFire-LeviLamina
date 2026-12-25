#pragma once

#include <string>
#include <string_view>

namespace xbf::game {

namespace FC {
inline constexpr const char* Black          = "§0";
inline constexpr const char* Gold           = "§6";
inline constexpr const char* Gray           = "§7";
inline constexpr const char* DarkGray       = "§8";
inline constexpr const char* Blue           = "§9";
inline constexpr const char* Green          = "§a";
inline constexpr const char* Aqua           = "§b";
inline constexpr const char* Red            = "§c";
inline constexpr const char* LightPurple    = "§d";
inline constexpr const char* Yellow         = "§e";
inline constexpr const char* White          = "§f";
inline constexpr const char* MaterialCopper = "§n";
inline constexpr const char* Bold           = "§l";
inline constexpr const char* Reset          = "§r";
} // namespace FC

// Convenience string concatenation: cat(FC::Green, FC::Bold, "text", someStdString).
template <class... Args>
std::string cat(Args const&... args) {
    std::string out;
    (out.append(std::string_view(args)), ...);
    return out;
}

} // namespace xbf::game
