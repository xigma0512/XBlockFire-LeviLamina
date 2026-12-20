#pragma once

#include "xbf/api/Math.h"
#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

#include <string>
#include <utility>
#include <variant>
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

// Template-literal rendering of `variable(key)`: "undefined" when the key was never set.
inline std::string jsVariableText(std::string const& key) {
    auto v = variable(key);
    if (!v) return "undefined";
    if (auto const* d = std::get_if<double>(&*v)) return Lang::detail::numberToString(*d);
    if (auto const* b = std::get_if<bool>(&*v)) return *b ? "true" : "false";
    return std::get<std::string>(*v);
}

// `variable(key) as TeamEnum` compared against Attacker/Defender: nullopt for anything else / unset.
inline std::optional<TeamEnum> variableTeam(std::string const& key) {
    auto s = variableString(key);
    if (s == "Attacker") return TeamEnum::Attacker;
    if (s == "Defender") return TeamEnum::Defender;
    return std::nullopt;
}

} // namespace xbf::game::PhaseHelpers
