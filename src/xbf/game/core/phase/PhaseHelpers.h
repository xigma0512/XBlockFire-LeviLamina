#pragma once

#include "xbf/api/Math.h"
#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/Variable.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace xbf::game::PhaseHelpers {

// `[...players].sort(() => 0.5 - Math.random())`: any uniform shuffle is fine (Fisher-Yates).
inline void shufflePlayers(std::vector<Player*>& players) {
    for (size_t i = players.size(); i > 1; --i) {
        size_t j = (size_t)(xbf::math::random() * (double)i);
        if (j >= i) j = i - 1;
        std::swap(players[i - 1], players[j]);
    }
}

// `variable(key) as TeamEnum` compared against Attacker/Defender: nullopt for anything else / unset.
inline std::optional<TeamEnum> variableTeam(std::string const& key) {
    auto s = variableString(key);
    if (s == "Attacker") return TeamEnum::Attacker;
    if (s == "Defender") return TeamEnum::Defender;
    return std::nullopt;
}

} // namespace xbf::game::PhaseHelpers
