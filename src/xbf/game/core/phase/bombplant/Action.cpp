#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/Action.h"

#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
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
    gameEvents::roundStarted().emit(room().id());
    gameEvents::matchNotice().emit({room().id(), MatchNoticeEvent::Kind::Phase, L::translate("round.start"), 3 * 20});
}

void ActionPhase::on_running() {
    mCurrentTick--;
    voiceBroadcast(mCurrentTick);
    gameEvents::phaseTicked().emit(room().id());
    transitions();
}

void ActionPhase::on_exit() { LateShop::closeAll(); }

void ActionPhase::transitions() {
    using enum RoundEndReason;
    std::optional<RoundDecidedEvent> result;

    // Later conditions override earlier ones (time-up has the highest priority).
    if (MemberManager::getPlayers({.team = TeamEnum::Attacker, .is_alive = true}).empty()) result = {room().id(), TeamEnum::Defender, Eliminated};
    if (MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true}).empty()) result = {room().id(), TeamEnum::Attacker, Eliminated};
    // A whole team has left: the match is over.
    if (MemberManager::getPlayers({.team = TeamEnum::Attacker}).empty()) result = {room().id(), TeamEnum::Defender, TeamLeft, true};
    if (MemberManager::getPlayers({.team = TeamEnum::Defender}).empty()) result = {room().id(), TeamEnum::Attacker, TeamLeft, true};
    if (mCurrentTick <= 0) result = {room().id(), TeamEnum::Defender, TimeUp};

    if (result) endRound(room(), *result);
}

} // namespace xbf::game
