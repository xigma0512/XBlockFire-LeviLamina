#include "xbf/game/ui/form/lobby/TeamLists.h"

#include "xbf/api/Actors.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>

namespace xbf::game::TeamLists {

Names collect() {
    Names names;
    for (auto* player : MemberManager::getPlayers()) {
        auto  team = MemberManager::getPlayerTeam(*player);
        auto& list = team == TeamEnum::Attacker ? names.attackers
                   : team == TeamEnum::Defender ? names.defenders
                   // in the lobby those who did not choose are listed as spectators
                   : PhaseManager::inLobby() && !MemberManager::chosenTeam(*player) ? names.undecided
                                                                                    : names.spectators;
        list.push_back(nameOf(*player));
    }
    for (auto* list : {&names.attackers, &names.defenders, &names.spectators, &names.undecided}) std::ranges::sort(*list);
    return names;
}

std::vector<std::string> buttons(Names const& names, std::string const& viewer) {
    std::vector<std::string> out;

    auto add = [&](char letter, char const* titleKey, char const* titleColor, std::vector<std::string> const& list, char const* color) {
        std::string prefix = std::string("xt") + letter;
        out.push_back(cat(prefix, "H:", titleColor, L::translate(titleKey), " ", std::to_string(list.size())));
        if (list.empty()) return;
        std::string lines;
        for (auto const& name : list) lines += cat(lines.empty() ? "" : "\n", name == viewer ? FC::Yellow : color, name);
        out.push_back(cat(prefix, "N:", lines));
    };
    add('A', "team.Attacker", teamColor(TeamEnum::Attacker), names.attackers, FC::White);
    add('D', "team.Defender", teamColor(TeamEnum::Defender), names.defenders, FC::White);
    add('U', "team.auto", FC::White, names.undecided, FC::White);
    add('S', "team.Spectator", teamColor(TeamEnum::Spectator), names.spectators, FC::Gray);
    return out;
}

} // namespace xbf::game::TeamLists
