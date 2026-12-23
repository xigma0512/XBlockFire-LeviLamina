#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/Action.h"

#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/util/Lang.h"

#include <optional>

namespace xbf::game {

namespace {
constexpr const char* THIRTY_SEC_LEFT_SOUND_ID = "xblockfire.30_sec_left";

void voiceBroadcast(int currentTick) {
    if (currentTick == 30 * 20) Sound::playTo(THIRTY_SEC_LEFT_SOUND_ID, MemberManager::getPlayers());
}
} // namespace

void ActionPhase::on_entry() {
    gameEvents::matchNotice().emit({MatchNoticeEvent::Kind::Phase, L::translate("round.start"), 3 * 20});
}

void ActionPhase::on_running() {
    mCurrentTick--;
    voiceBroadcast(mCurrentTick);
    gameEvents::phaseTicked().emit();
    transitions();
}

void ActionPhase::on_exit() { LateShop::closeAll(); }

void ActionPhase::transitions() {
    std::optional<TeamEnum> roundWinner;
    bool                    isGameOver = false;

    // Later conditions override earlier ones (time-up has the highest priority).
    if (MemberManager::getPlayers({.team = TeamEnum::Attacker, .is_alive = true}).empty()) roundWinner = TeamEnum::Defender;
    if (MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true}).empty()) roundWinner = TeamEnum::Attacker;
    // A whole team has left: the match is over.
    if (MemberManager::getPlayers({.team = TeamEnum::Attacker}).empty()) {
        roundWinner = TeamEnum::Defender;
        isGameOver  = true;
    }
    if (MemberManager::getPlayers({.team = TeamEnum::Defender}).empty()) {
        roundWinner = TeamEnum::Attacker;
        isGameOver  = true;
    }
    if (mCurrentTick <= 0) {
        roundWinner = TeamEnum::Defender;
        isGameOver  = false;
    }

    if (roundWinner) endRound(*roundWinner, isGameOver);
}

} // namespace xbf::game
