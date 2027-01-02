#include "xbf/game/ui/hud/views/WaitingView.h"

#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/Sidebar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <cmath>

namespace xbf::game::WaitingView {

namespace {
void updateSubtitle(Room& room) {
    using enum MemberManager::StartCheck::State;
    auto        check  = MemberManager::checkStart(room.id());
    auto const* marker = check.state == Ready ? HudDriver::NOTICE_COUNT : HudDriver::NOTICE_WAIT;
    std::string text;
    switch (check.state) {
    case Ready: {
        auto seconds = (long long)std::floor(room.phases().getPhase().currentTick() / 20.0 + 0.5);
        text         = L::translate("hud.start_in", std::to_string(seconds));
        break;
    }
    case Off: text = L::translate("hud.waiting_admin"); break;
    case NeedBothTeams: text = L::translate("game.wait_teams"); break;
    case NeedHuman: text = L::translate("game.wait_human"); break;
    case NeedPlayers: text = L::translate("hud.waiting", check.players, check.needed); break;
    }
    // Who watches a teammate has the watching bar in that box.
    auto players = room.players();
    std::erase_if(players, [](Player* player) { return TeammateView::isActive(*player); });
    HudDriver::pushSubtitle(players, cat(marker, FC::White, text), 2);
}
} // namespace

void update(Room& room) {
    updateSubtitle(room);
    Sidebar::update(room);
}

} // namespace xbf::game::WaitingView
