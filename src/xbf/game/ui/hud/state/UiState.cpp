#include "xbf/game/ui/hud/state/UiState.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <map>
#include <optional>
#include <unordered_map>

namespace xbf::game::UiStateManager {

namespace {
struct UiMessage {
    std::string text;
    int64_t     expireTick;
};

std::unordered_map<PlayerId, UiMessage> roundEndMessages;
std::unordered_map<PlayerId, UiMessage> notifyMessages;
std::map<RoomId, UiMessage>             phaseMessages;

int64_t now() { return (int64_t)scheduler().currentTick(); }
} // namespace

void setRoundEndMessage(Room& room, TeamEnum winner, bool isGameOver) {
    int64_t expireTick = now() + 6 * 20;
    phaseMessages.erase(room.id());

    for (auto* player : room.players()) {
        auto        playerTeam = MemberManager::getPlayerTeam(*player);
        bool        isPlaying  = playerTeam == TeamEnum::Attacker || playerTeam == TeamEnum::Defender;
        bool        isWinner   = playerTeam == winner;
        char const* color      = !isPlaying ? FC::White : isWinner ? FC::Green : FC::Red;

        std::string winText;
        if (isGameOver) {
            // not the side that won: the teams have switched sides during the match
            winText = isWinner ? L::translate("game.over.win") : L::translate("game.over.loss");
            if (!isPlaying) winText = L::translate("game.over.spectator");
        } else if (!isPlaying) {
            winText = L::translate(winner == TeamEnum::Attacker ? "results.attacker_win" : "results.defender_win");
        } else {
            winText = isWinner ? L::translate("round.end.win") : L::translate("round.end.loss");
        }

        roundEndMessages[idOf(*player)] = UiMessage{cat(color, winText), expireTick};
    }
}

std::optional<std::string> getRoundEndMessage(Player const& player) {
    auto it = roundEndMessages.find(idOf(player));
    if (it == roundEndMessages.end()) return std::nullopt;

    std::string const phase = std::string(Rooms::of(player).phases().getPhase().phaseId());
    bool isPersistentPhase = phase == BombPlantPhaseEnum::RoundEnd || phase == BombPlantPhaseEnum::Gameover
                          || phase == DeathmatchPhaseEnum::Gameover;

    if (isPersistentPhase || now() <= it->second.expireTick) return it->second.text;

    roundEndMessages.erase(it);
    return std::nullopt;
}

void setNotifyMessage(Room& room, std::string const& text, int duration) {
    int64_t expireTick = now() + duration;
    for (auto* player : room.players()) notifyMessages[idOf(*player)] = UiMessage{text, expireTick};
}

std::optional<std::string> getNotifyMessage(Player const& player) {
    auto it = notifyMessages.find(idOf(player));
    if (it == notifyMessages.end()) return std::nullopt;

    if (now() <= it->second.expireTick) return it->second.text;

    notifyMessages.erase(it);
    return std::nullopt;
}

void setPhaseMessage(RoomId room, std::string const& text, int duration) { phaseMessages[room] = UiMessage{text, now() + duration}; }

std::optional<std::string> getPhaseMessage(RoomId room) {
    auto it = phaseMessages.find(room);
    if (it == phaseMessages.end()) return std::nullopt;
    if (now() <= it->second.expireTick) return it->second.text;
    phaseMessages.erase(it);
    return std::nullopt;
}

void forget(PlayerId player) {
    roundEndMessages.erase(player);
    notifyMessages.erase(player);
}

void clearState(RoomId room) {
    phaseMessages.erase(room);
    auto isOfRoom = [room](auto const& entry) { return MemberManager::roomOf(entry.first) == room; };
    std::erase_if(roundEndMessages, isOfRoom);
    std::erase_if(notifyMessages, isOfRoom);
}

void clearState() {
    phaseMessages.clear();
    roundEndMessages.clear();
    notifyMessages.clear();
}

} // namespace xbf::game::UiStateManager
