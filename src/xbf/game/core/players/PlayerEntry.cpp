#include "xbf/game/core/players/PlayerEntry.h"

#include "xbf/api/Events.h"
#include "xbf/api/Forms.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/SmallLobby.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::PlayerEntry {

namespace {
constexpr const char* MEMBER_JOIN_SOUND_ID  = "random.pop";
constexpr const char* MEMBER_LEAVE_SOUND_ID = "random.pop2";

Subs gSubs;

// Not of the small lobby, and not of the bots that come and go by themselves.
bool worthTelling(Room& room, std::string const& playerName) {
    if (room.id() == kLobbyRoom) return false;
    if (!MatchSettings::get().rooms.autoBots) return true;
    auto* player = findPlayerByName(playerName);
    return player ? !BotManager::isBot(*player) : !BotManager::isBotName(playerName);
}

void announceJoin(Room& room, std::string const& playerName) {
    if (!worthTelling(room, playerName)) return;
    Chat::announce(cat(FC::Green, L::translate("member.join", playerName)), room.players());
    Sound::playTo(MEMBER_JOIN_SOUND_ID, room.players(), SoundOptions{.volume = 0.8f, .pitch = 1.4f});
}

void announceLeave(Room& room, std::string const& playerName) {
    if (!worthTelling(room, playerName)) return;
    Chat::announce(cat(FC::Red, L::translate("member.leave", playerName)), room.players());
    Sound::playTo(MEMBER_LEAVE_SOUND_ID, room.players(), SoundOptions{.volume = 0.8f, .pitch = 0.8f});
}

void joinRoom(Player& player) {
    MemberManager::add(player, MemberManager::defaultRoom());
    announceJoin(Rooms::of(player), nameOf(player));
}

// The leaver is already gone (one tick after playerLeave).
void leaveRoom(PlayerId id, std::string const& playerName) {
    auto& room = Rooms::of(id);
    MemberManager::remove(id);
    announceLeave(room, playerName);
}

// Who has just joined waits for it.
TeamEnum sideOfNextRound(Room& room, TeamEnum team) {
    if (room.gameMode() != GameModeEnum::BombPlant || team == TeamEnum::Spectator) return team;
    int  played = (int)(room.variables().number("attacker_score", 0) + room.variables().number("defender_score", 0));
    bool ended  = room.phases().getPhase().phaseId() == BombPlantPhaseEnum::RoundEnd;
    if (!MatchRules::switchesSidesAfter(room.rules().bombPlant, ended ? played : played + 1)) return team;
    return team == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
}

// What somebody who has just joined a running match is told.
std::string joinHint(Player& player) {
    Room& room = Rooms::of(player);
    if (room.phases().getPhase().phaseId().ends_with(".gameover")) return L::translate("member.watching");
    auto team = MemberManager::pendingTeam(player).value_or(sideOfNextRound(room, MemberManager::getPlayerTeam(player)));
    if (team == TeamEnum::Spectator) return L::translate("member.spectating");
    bool rounds = room.gameMode() == GameModeEnum::BombPlant;
    return L::translate(
        rounds ? "member.back.next_round" : "member.back.respawn",
        L::translate(cat("team.", toString(team)))
    );
}

// Puts somebody who is new in the room where they belong.
void arrive(Player& player) {
    if (Rooms::of(player).phases().matchRunning()) {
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

void enter(Player& player) {
    // Drawn into a team while still loading, and already placed on the map with everything. (Whoever comes back after
    // leaving is not in the room before joinRoom.)
    bool placed = MemberManager::isFighting(player);
    joinRoom(player);
    if (placed && Rooms::of(player).phases().matchRunning()) return;
    arrive(player);
}
} // namespace

void move(Player& player, Room& room) {
    Room& from = Rooms::of(player);
    if (&from == &room) return;

    PlayerDeathHandler::countNow(player); // a death still counts where it happened
    if (from.id() != kLobbyRoom) from.c4().dropFrom(player);
    gameEvents::leavingRoom().emit(player);
    closeAllForms(player);
    PhaseHelpers::disarm(player);
    LoadoutManager::initialize(player);

    MemberManager::move(player, room.id());
    announceLeave(from, nameOf(player));
    announceJoin(room, nameOf(player));

    if (room.phases().matchRunning()) arrive(player);
    else PhaseHelpers::returnToLobby(player); // also a bot: it may stand on the map of the other room
}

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
