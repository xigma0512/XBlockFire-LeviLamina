#include "xbf/game/player/PlayerChat.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Server.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::PlayerChat {

namespace {
Subs gSubs;
}

void init() {
    gSubs.add(events::playerChat(), [](events::PlayerChat& ev) {
        ev.cancel = true;
        auto team = MemberManager::getPlayerTeam(ev.player);
        auto line = L::translate(
            "chat.format",
            teamColor(team),
            L::translate(cat("team.", toString(team))),
            nameOf(ev.player),
            ev.message
        );
        for (auto* player : allPlayers()) sendMessage(*player, line);
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::PlayerChat
