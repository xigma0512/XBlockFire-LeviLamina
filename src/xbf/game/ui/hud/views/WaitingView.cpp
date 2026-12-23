#include "xbf/game/ui/hud/views/WaitingView.h"

#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/Sidebar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <cmath>

namespace xbf::game::WaitingView {

namespace {
void updateSubtitle() {
    std::string text;
    switch (MemberManager::startState()) {
    case MemberManager::StartState::Ready: {
        auto seconds = (long long)std::floor(PhaseManager::getPhase().currentTick() / 20.0 + 0.5);
        text         = cat(FC::Green, L::translate("hud.start_in", std::to_string(seconds)));
        break;
    }
    case MemberManager::StartState::NeedBothTeams: text = cat(FC::Yellow, L::translate("game.wait_teams")); break;
    default: text = cat(FC::Yellow, L::translate("hud.waiting")); break;
    }
    HudDriver::pushSubtitle(MemberManager::getPlayers(), cat(FC::Bold, text), 2);
}
} // namespace

void update() {
    updateSubtitle();
    Sidebar::update(false);
}

} // namespace xbf::game::WaitingView
