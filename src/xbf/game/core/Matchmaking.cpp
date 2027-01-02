#include "xbf/game/core/Matchmaking.h"

#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/PlayerEntry.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::Matchmaking {

namespace {
int peopleIn(Room& room) { return MemberManager::people(room.id()).total(); }

bool isRunning(Room& room) {
    return room.phases().matchRunning() && !room.phases().getPhase().phaseId().ends_with(".gameover");
}
} // namespace

bool isWaiting(Room& room) { return !room.phases().matchRunning(); }

bool hasPlace(Room& room) { return peopleIn(room) < MatchSettings::get().rooms.maxPlayers; }

Result enter(Player& player, Room& room, bool spectate) {
    if (&Rooms::of(player) == &room) return Result::AlreadyThere;
    if (!spectate && !hasPlace(room)) return Result::Full;

    // What was chosen in another room does not count in this one.
    if (spectate) MemberManager::chooseTeam(player, TeamEnum::Spectator);
    else MemberManager::clearChosenTeam(player);
    PlayerEntry::move(player, room);

    if (isWaiting(room)) return Result::Joined;
    bool watches = MemberManager::getPlayerTeam(player) == TeamEnum::Spectator && !MemberManager::pendingTeam(player);
    if (spectate) {
        if (!watches) TeamSelection::apply(player, TeamEnum::Spectator, false);
    } else if (watches) {
        TeamSelection::apply(player, TeamSelection::smallerTeam(room, idOf(player)), false);
    }
    return Result::Joined;
}

Room* bestFor(Player const& player) {
    auto const& rules = MatchSettings::get().rooms;
    auto const  here  = MemberManager::roomOf(player);

    Room *waiting = nullptr, *running = nullptr, *empty = nullptr;
    int   inWaiting = 0, inRunning = -1;
    for (auto* room : Rooms::all()) {
        if (room->id() == here) continue;
        int people = peopleIn(*room);
        if (people >= rules.maxPlayers) continue;
        if (isWaiting(*room)) {
            if (people > inWaiting) {
                waiting   = room;
                inWaiting = people;
            }
            if (people == 0 && (!empty || (empty->gameMode() != GameModeEnum::BombPlant && room->gameMode() == GameModeEnum::BombPlant)))
                empty = room;
        } else if (isRunning(*room) && people < 2 * rules.teamSize && people > inRunning) {
            running   = room;
            inRunning = people;
        }
    }
    return waiting ? waiting : running ? running : empty;
}

bool leave(Player& player) {
    if (!MatchSettings::get().rooms.lobby || MemberManager::roomOf(player) == kLobbyRoom) return false;
    MemberManager::clearChosenTeam(player);
    PlayerEntry::move(player, Rooms::get(kLobbyRoom));
    return true;
}

} // namespace xbf::game::Matchmaking
