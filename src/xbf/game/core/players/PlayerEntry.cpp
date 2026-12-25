#include "xbf/game/core/players/PlayerEntry.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::PlayerEntry {

namespace {
constexpr const char* MEMBER_JOIN_SOUND_ID  = "random.pop";
constexpr const char* MEMBER_LEAVE_SOUND_ID = "random.pop2";

Subs gSubs;

void joinRoom(Player& player) {
    MemberManager::add(player);

    auto text = cat(FC::Green, L::translate("member.join", nameOf(player)));
    Chat::announce(text, MemberManager::getPlayers());
    Sound::playTo(MEMBER_JOIN_SOUND_ID, MemberManager::getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 1.4f});
}

// The leaver is already gone (one tick after playerLeave).
void leaveRoom(PlayerId id, std::string const& playerName) {
    MemberManager::remove(id);

    auto text = cat(FC::Red, L::translate("member.leave", playerName));
    Chat::announce(text, MemberManager::getPlayers());
    Sound::playTo(MEMBER_LEAVE_SOUND_ID, MemberManager::getPlayers(), SoundOptions{.volume = 0.8f, .pitch = 0.8f});
}

// What somebody who has just joined a running match is told.
std::string joinHint(Player& player) {
    if (PhaseManager::getPhase().phaseId().ends_with(".gameover")) return L::translate("member.watching");
    auto team = MemberManager::pendingTeam(player).value_or(TeamSelection::sideOfNextLife(MemberManager::getPlayerTeam(player)));
    if (team == TeamEnum::Spectator) return L::translate("member.spectating");
    bool rounds = gameroom().gameMode() == GameModeEnum::BombPlant;
    return L::translate(
        rounds ? "member.back.next_round" : "member.back.respawn",
        L::translate(cat("team.", toString(team)))
    );
}

void enter(Player& player) {
    // Drawn into a team while still loading, and already placed on the map with everything. (Whoever comes back after
    // leaving is not in the room before joinRoom.)
    bool placed = MemberManager::isFighting(player);
    joinRoom(player);
    if (placed && PhaseManager::matchRunning()) return;
    if (PhaseManager::matchRunning()) {
        // With a team the next round, or the deathmatch's respawn, brings the player into the fight.
        PhaseHelpers::disarm(player);
        setupLobbyPlayer(player);
        PhaseHelpers::spectate(player);
        // Coming back does not show more than staying would have.
        if (MemberManager::getPlayerTeam(player) != TeamEnum::Spectator) TeammateView::start(player);
        sendMessage(player, cat(FC::Yellow, joinHint(player)));
    } else if (isSimulated(player)) {
        PhaseHelpers::resetForLobby(player); // a bot stays where it was put
    } else {
        PhaseHelpers::returnToLobby(player); // may have left in the middle of a match
    }
}
} // namespace

void init() {
    gSubs.add(events::worldLoad(), [] {
        for (auto* player : allPlayers()) enter(*player);
    });

    gSubs.add(events::playerJoin(), enter);

    gSubs.add(events::playerLeave(), [](Player& player) {
        scheduler().run([id = idOf(player), name = nameOf(player)] { leaveRoom(id, name); });
    });
}

void shutdown() {
    gSubs.clear();
    MemberManager::clear();
}

} // namespace xbf::game::PlayerEntry
