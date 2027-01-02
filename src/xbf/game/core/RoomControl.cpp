#include "xbf/game/core/RoomControl.h"

#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/core/players/PlayerEntry.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::RoomControl {

Room* open(GameModeEnum gameMode, int gameMapId) {
    auto* room = Rooms::open(gameMode, gameMapId);
    if (!room) return nullptr;
    room->c4().init();
    room->phases().init();
    return room;
}

void close(Room& room) {
    if (room.id() == kFirstRoom || !room.isOpen()) return;

    // The end of a match, at once: the phases do not get another tick.
    PlayerDeathHandler::finishRound(room.id());
    LateShop::closeAll(room.id());
    room.c4().reset();
    gameEvents::matchStopped().emit(room.id());
    gameEvents::returningToLobby().emit(room.id());
    PhaseHelpers::clearBattlefield(room);

    Room& first = Rooms::get(kFirstRoom);
    for (auto* player : room.players()) PlayerEntry::move(*player, first);

    ActorManager::clear(room.id()); // nobody holds a gun of its match any more
    room.phases().shutdown();
    room.c4().shutdown();
    MemberManager::restoreChosenTeams(room.id()); // forgets who played in it
    Rooms::close(room);
}

} // namespace xbf::game::RoomControl
