#include "xbf/game/ui/hud/Hud.h"

#include "xbf/api/Actors.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/results/MatchResults.h"
#include "xbf/game/ui/hud/components/HitMarker.h"
#include "xbf/game/ui/hud/components/KillFeed.h"
#include "xbf/game/ui/hud/components/OverheadTags.h"
#include "xbf/game/ui/hud/components/PauseTable.h"
#include "xbf/game/ui/hud/components/Sidebar.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/hud/views/ActionView.h"
#include "xbf/game/ui/hud/views/DeathmatchActionView.h"
#include "xbf/game/ui/hud/views/WaitingView.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::Hud {

namespace {
Subs gSubs;

void updateView() {
    auto phase = PhaseManager::getPhase().phaseId();
    if (phase.ends_with(".idle")) WaitingView::update();
    else if (phase.starts_with("deathmatch.")) DeathmatchActionView::update();
    else ActionView::update();
}

// The dead: whose view they see. As the subtitle, for the action bar counts down to the respawn, and the text next to the
// match bar cannot hold a name (TopBar.h).
void showWatched() {
    for (auto* player : MemberManager::getPlayers()) {
        if (!TeammateView::isActive(*player)) continue;
        auto* mate = TeammateView::watchedBy(*player);
        if (!mate && !(hasLivingBody(*player) && TeammateView::choices(*player).empty())) continue; // the death screen
        auto  text = mate ? L::translate("hud.watching", nameOf(*mate)) : L::translate("hud.watching.nobody");
        HudDriver::pushSubtitle(*player, text, 5, "watching");
    }
}

void showNotice(MatchNoticeEvent const& ev) {
    switch (ev.kind) {
    case MatchNoticeEvent::Kind::Phase:
        UiStateManager::setPhaseMessage(ev.text, ev.ticks);
        break;
    case MatchNoticeEvent::Kind::News:
        UiStateManager::setNotifyMessage(ev.text, ev.ticks);
        break;
    }
}

void finishMatch(MatchFinishedEvent const& ev) {
    if (ev.winner) UiStateManager::setRoundEndMessage(*ev.winner, true);
    MatchResults::show(ev);
}

// Nothing of the match stays on the screen.
void clearMatch() {
    HudDriver::clearTitle(TopBar::CATEGORY);
    Sidebar::clear();
}
} // namespace

void init() {
    HudDriver::init();
    Sidebar::init();
    OverheadTags::init();
    HitMarker::init();
    gSubs.add(gameEvents::phaseTicked(), updateView);
    gSubs.add(gameEvents::phaseTicked(), showWatched);
    gSubs.add(gameEvents::phaseTicked(), PauseTable::update);
    gSubs.add(gameEvents::matchNotice(), showNotice);
    gSubs.add(gameEvents::roundDecided(), [](RoundDecidedEvent const& ev) {
        UiStateManager::setRoundEndMessage(ev.winner, ev.matchOver);
    });
    gSubs.add(gameEvents::matchFinished(), finishMatch);
    gSubs.add(gameEvents::matchStopped(), UiStateManager::clearState);
    gSubs.add(gameEvents::returningToLobby(), clearMatch);
    gSubs.add(gameEvents::deathCounted(), KillFeed::pushDeath);
    gSubs.add(gameEvents::playerHint(), [](PlayerHintEvent const& ev) {
        HudDriver::pushActionbar(ev.player, ev.text, ev.ticks);
    });
    gSubs.add(gameEvents::scopeChanged(), HudDriver::setScoped);
    gSubs.add(gameEvents::crosshairChanged(), HudDriver::setCrosshair);
}

void shutdown() {
    gSubs.clear();
    OverheadTags::shutdown();
    HitMarker::shutdown();
    KillFeed::shutdown();
    PauseTable::shutdown();
    Sidebar::shutdown();
    HudDriver::shutdown();
    UiStateManager::clearState();
}

} // namespace xbf::game::Hud
