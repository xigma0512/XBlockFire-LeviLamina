#include "xbf/game/ui/form/rooms/RoomText.h"

#include "xbf/game/core/MapVote.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>

namespace xbf::game::RoomText {

std::string name(Room& room) {
    auto const map = MapRegister::hasMap(room.gameMapId()) ? MapRegister::getMap(room.gameMapId()).shortName : std::string();
    return L::translate("rooms.room", room.id() + 1, L::translate(cat("rooms.mode.", toString(room.gameMode()))), map);
}

std::string state(Room& room) {
    auto phase = room.phases().getPhase().phaseId();
    if (phase.ends_with(".gameover"))
        return L::translate(MapVote::ticksNeeded(room.id()) > 0 ? "rooms.state.voting" : "rooms.state.over");
    if (room.phases().matchRunning()) {
        return L::translate(
            "rooms.state.playing",
            (int)room.variables().number("attacker_score", 0),
            (int)room.variables().number("defender_score", 0)
        );
    }
    if (MemberManager::checkStart(room.id()).state != MemberManager::StartCheck::State::Ready)
        return L::translate("rooms.state.waiting");
    int  seconds = (room.phases().getPhase().currentTick() + 19) / 20;
    auto rest    = std::to_string(seconds % 60);
    return L::translate("rooms.state.countdown", std::to_string(seconds / 60) + ":" + std::string(2 - rest.size(), '0') + rest);
}

std::string people(Room& room) {
    int count = MemberManager::people(room.id()).total(), most = MatchSettings::get().rooms.maxPlayers;
    return L::translate(count < most ? "rooms.people" : "rooms.full", count, most, state(room));
}

int bots(Room& room) {
    auto players = room.players();
    return (int)std::ranges::count_if(players, [](Player* player) { return BotManager::isBot(*player); });
}

} // namespace xbf::game::RoomText
