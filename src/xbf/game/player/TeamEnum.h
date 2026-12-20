#pragma once

#include <optional>
#include <string>

namespace xbf::game {

// modules/player/TeamEnum.ts (string values are used verbatim in commands / chat / map tables).
enum class TeamEnum { Attacker, Defender, Spectator };

inline char const* toString(TeamEnum team) {
    switch (team) {
    case TeamEnum::Attacker: return "Attacker";
    case TeamEnum::Defender: return "Defender";
    case TeamEnum::Spectator: return "Spectator";
    }
    return "Spectator";
}

inline std::optional<TeamEnum> parseTeam(std::string const& s) {
    if (s == "Attacker") return TeamEnum::Attacker;
    if (s == "Defender") return TeamEnum::Defender;
    if (s == "Spectator") return TeamEnum::Spectator;
    return std::nullopt;
}

} // namespace xbf::game
