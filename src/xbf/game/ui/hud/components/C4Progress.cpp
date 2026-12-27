#include "xbf/game/ui/hud/components/C4Progress.h"

#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include <algorithm>
#include <optional>
#include <string>

namespace xbf::game::C4Progress {

namespace {
constexpr std::size_t NAME_BYTES = 48; // the rest of the text and its colors fit beside it
constexpr int         LAST_STEP  = (1 << STEP_BITS) - 1;

struct Shown {
    PlayerId      worker;
    bool          defusing;
    std::uint64_t refresh;
    std::string   text;
};
std::optional<Shown> gShown;
Subs                 gSubs;

std::string shortened(std::string name) {
    if (name.size() <= NAME_BYTES) return name;
    std::size_t end = NAME_BYTES;
    while (end > 0 && ((unsigned char)name[end] & 0xC0) == 0x80) --end; // not inside a character
    return name.substr(0, end) + "…";
}

// Up to LEAD bytes, with nothing to be seen: format codes, and for the last one or two bytes a space.
std::string filled(std::string text) {
    std::size_t const code = std::string_view(FC::Reset).size();
    while (text.size() + code <= LEAD) text += FC::Reset;
    text.resize(LEAD, ' ');
    return text;
}

std::string build(Player& worker, bool defusing, C4Work const& work) {
    int  step = std::clamp((work.ticksTotal - work.ticksLeft) * (LAST_STEP + 1) / work.ticksTotal, 0, LAST_STEP);
    auto text = cat("§u§8§", defusing ? "b" : "a");
    for (int bit = STEP_BITS - 1; bit >= 0; --bit) text += (step >> bit) & 1 ? "§b" : "§a";
    auto name = cat(teamColor(MemberManager::getPlayerTeam(worker)), shortened(nameOf(worker)), FC::Reset);
    return filled(cat(text, FC::Reset, L::translate(defusing ? "hud.c4.defusing" : "hud.c4.planting", name)));
}

// Who is at it now, while the round is not decided yet; nullptr: nobody.
Player* workerOf(std::optional<C4Work> const& work) {
    auto phase = PhaseManager::getPhase().phaseId();
    if (!work || PhaseManager::isPhaseTransitioning()) return nullptr;
    if (phase != BombPlantPhaseEnum::Action && phase != BombPlantPhaseEnum::C4Planted) return nullptr;
    auto* worker = findPlayer(work->player);
    return worker && MemberManager::isFighting(*worker) ? worker : nullptr;
}

bool maySee(Player const& viewer, Player const& worker) {
    if (idOf(viewer) == idOf(worker) || !MemberManager::includePlayer(viewer)) return false;
    return MemberManager::isWatching(viewer) || MemberManager::getPlayerTeam(viewer) == MemberManager::getPlayerTeam(worker);
}

void update() {
    auto&       c4     = C4Manager::getHandler();
    auto const  work   = c4.work();
    auto*       worker = workerOf(work);
    if (worker) {
        bool defusing = c4.stateTag() == C4StateEnum::Planted;
        auto refresh  = scheduler().currentTick() / TopBar::REFRESH;
        if (!gShown || gShown->worker != work->player || gShown->defusing != defusing || gShown->refresh != refresh)
            gShown = Shown{work->player, defusing, refresh, build(*worker, defusing, *work)};
    } else if (!gShown) {
        return;
    }
    for (auto* player : allPlayers()) {
        if (BotManager::isBot(*player)) continue;
        HudDriver::setLead(*player, worker && maySee(*player, *worker) ? gShown->text : std::string());
    }
    if (!worker) gShown.reset();
}
} // namespace

void init() { gSubs.add(events::tick(), update); } // not phaseTicked(): there is none for some ticks when the phase changes

void shutdown() {
    gSubs.clear();
    gShown.reset();
}

} // namespace xbf::game::C4Progress
