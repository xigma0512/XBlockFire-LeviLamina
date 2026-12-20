#include "xbf/game/ui/hud/state/UiState.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <unordered_map>

namespace xbf::game::UiStateManager {

namespace {
struct UiMessage {
    std::string text;
    int64_t     expireTick;
};

std::unordered_map<PlayerId, UiMessage> roundEndMessages;
std::unordered_map<PlayerId, UiMessage> notifyMessages;

int64_t now() { return (int64_t)scheduler().currentTick(); }
} // namespace

void setRoundEndMessage(TeamEnum winner, bool isGameOver) {
    int64_t expireTick = now() + 6 * 20;

    for (auto* player : MemberManager::getPlayers()) {
        auto        playerTeam = MemberManager::getPlayerTeam(*player);
        bool        isWinner   = playerTeam == winner;
        char const* color      = isWinner ? FC::Green : FC::Red;

        std::string winText;
        if (isGameOver) {
            winText = winner == TeamEnum::Attacker ? L::translate("game.over.attacker_win")
                                                   : L::translate("game.over.defender_win");
        } else {
            winText = isWinner ? L::translate("round.end.win") : L::translate("round.end.loss");
        }

        roundEndMessages[idOf(*player)] = UiMessage{cat(color, FC::Bold, winText), expireTick};
    }
}

std::optional<std::string> getRoundEndMessage(Player const& player) {
    auto it = roundEndMessages.find(idOf(player));
    if (it == roundEndMessages.end()) return std::nullopt;

    std::string const phase = std::string(PhaseManager::getPhase().phaseId());
    bool isPersistentPhase = phase == BombPlantPhaseEnum::RoundEnd || phase == BombPlantPhaseEnum::Gameover
                          || phase == DeathmatchPhaseEnum::Gameover;

    if (isPersistentPhase || now() <= it->second.expireTick) return it->second.text;

    roundEndMessages.erase(it);
    return std::nullopt;
}

void setNotifyMessage(std::string const& text, int duration) {
    int64_t expireTick = now() + duration;
    for (auto* player : MemberManager::getPlayers()) notifyMessages[idOf(*player)] = UiMessage{text, expireTick};
}

std::optional<std::string> getNotifyMessage(Player const& player) {
    auto it = notifyMessages.find(idOf(player));
    if (it == notifyMessages.end()) return std::nullopt;

    if (now() <= it->second.expireTick) return it->second.text;

    notifyMessages.erase(it);
    return std::nullopt;
}

void clearState() {
    roundEndMessages.clear();
    notifyMessages.clear();
}

} // namespace xbf::game::UiStateManager
