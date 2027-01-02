#include "xbf/game/ui/hud/Hud.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/ui/form/results/MatchResults.h"
#include "xbf/game/ui/hud/components/C4Progress.h"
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
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::Hud {

namespace {
constexpr int LOBBY_INTERVAL = 10; // ticks

Subs gSubs;

void updateView(RoomId id) {
    auto& room  = Rooms::get(id);
    auto  phase = room.phases().getPhase().phaseId();
    if (phase.ends_with(".idle")) WaitingView::update(room);
    else if (phase.starts_with("deathmatch.")) DeathmatchActionView::update(room);
    else ActionView::update(room);
}

void showNotice(MatchNoticeEvent const& ev) {
    switch (ev.kind) {
    case MatchNoticeEvent::Kind::Phase:
        UiStateManager::setPhaseMessage(ev.room, ev.text, ev.ticks);
        break;
    case MatchNoticeEvent::Kind::News:
        UiStateManager::setNotifyMessage(Rooms::get(ev.room), ev.text, ev.ticks);
        break;
    }
}

void finishMatch(MatchFinishedEvent const& ev) {
    if (ev.winner) UiStateManager::setRoundEndMessage(Rooms::get(ev.room), *ev.winner, true);
    MatchResults::show(ev);
}

// The small lobby has no phases that would ask for its screen. The names of the items are hidden (WorldSetup.cpp):
// what the one in the hand does is written above the hotbar.
void updateSmallLobby() {
    if (!MatchSettings::get().rooms.lobby || scheduler().currentTick() % LOBBY_INTERVAL != 0) return;
    Room& lobby = Rooms::get(kLobbyRoom);
    Sidebar::update(lobby);
    for (auto* player : lobby.players()) {
        auto type = typeOf(getSlot(*player, selectedSlot(*player)));
        char const* hint = type == ItemIds::QuickJoin ? "hud.item.quick_join"
                         : type == ItemIds::RoomList  ? "hud.item.rooms"
                         : type == ItemIds::AdminMenu ? "hud.item.admin"
                                                      : "hud.item.none";
        HudDriver::pushActionbar(*player, cat(HudDriver::HINT_BOX, L::translate(hint)), LOBBY_INTERVAL + 2);
    }
}

// Nothing of the match stays on the screen.
void clearMatch(RoomId id) {
    HudDriver::clearTitle(Rooms::get(id).present(), TopBar::CATEGORY);
    Sidebar::clear(id);
}
} // namespace

void init() {
    HudDriver::init();
    gSubs.add(gameEvents::leavingRoom(), [](Player& player) {
        Sidebar::leave(player);
        PauseTable::leave(player); // before clearMessages(), which only forgets what was sent
        KillFeed::leave(player);
        HudDriver::clearMessages(player);
        HudDriver::clearTitle(player, TopBar::CATEGORY);
    });
    gSubs.add(events::tick(), updateSmallLobby);
    Sidebar::init();
    OverheadTags::init();
    HitMarker::init();
    C4Progress::init();
    gSubs.add(gameEvents::phaseTicked(), updateView);
    gSubs.add(gameEvents::phaseTicked(), [](RoomId room) { PauseTable::update(Rooms::get(room)); });
    gSubs.add(gameEvents::matchNotice(), showNotice);
    gSubs.add(gameEvents::roundDecided(), [](RoundDecidedEvent const& ev) {
        UiStateManager::setRoundEndMessage(Rooms::get(ev.room), ev.winner, ev.matchOver);
    });
    gSubs.add(gameEvents::matchFinished(), finishMatch);
    gSubs.add(gameEvents::matchStopped(), [](RoomId room) { UiStateManager::clearState(room); });
    gSubs.add(gameEvents::returningToLobby(), clearMatch);
    gSubs.add(gameEvents::deathCounted(), KillFeed::pushDeath);
    gSubs.add(gameEvents::playerHint(), [](PlayerHintEvent const& ev) {
        if (TeammateView::isActive(ev.player)) return; // about the own body, and the teammate's ammunition is there
        HudDriver::pushActionbar(ev.player, cat(HudDriver::HINT_BOX, ev.text), ev.ticks);
    });
    gSubs.add(gameEvents::scopeChanged(), HudDriver::setScoped);
    gSubs.add(gameEvents::crosshairChanged(), HudDriver::setCrosshair);
}

void shutdown() {
    gSubs.clear();
    OverheadTags::shutdown();
    HitMarker::shutdown();
    C4Progress::shutdown();
    KillFeed::shutdown();
    PauseTable::shutdown();
    Sidebar::shutdown();
    HudDriver::shutdown();
    UiStateManager::clearState();
}

} // namespace xbf::game::Hud
