#include "xbf/game/ui/hud/components/C4Progress.h"

#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include <algorithm>
#include <map>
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
    std::string   own, teammate; // for whoever does it, and for the others
};
std::map<RoomId, Shown> gShown; // one per room where somebody is at it
Subs                 gSubs;

std::string shortened(std::string name) {
    if (name.size() <= NAME_BYTES) return name;
    std::size_t end = NAME_BYTES;
    while (end > 0 && ((unsigned char)name[end] & 0xC0) == 0x80) --end; // not inside a character
    return name.substr(0, end) + "…";
}

std::string filled(std::string text) {
    text.resize(LEAD, FILLER);
    return text;
}

std::string build(char const* whose, std::string const& label, bool defusing, C4Work const& work) {
    int  step = std::clamp((work.ticksTotal - work.ticksLeft) * (LAST_STEP + 1) / work.ticksTotal, 0, LAST_STEP);
    auto text = cat("§u§", whose, "§", defusing ? "b" : "a");
    for (int bit = STEP_BITS - 1; bit >= 0; --bit) text += (step >> bit) & 1 ? "§b" : "§a";
    return filled(cat(text, FC::Reset, label));
}

Shown build(Player& worker, bool defusing, C4Work const& work, std::uint64_t refresh) {
    auto doing = L::translate(defusing ? "hud.c4.defusing" : "hud.c4.planting");
    auto name  = cat(teamColor(MemberManager::getPlayerTeam(worker)), shortened(nameOf(worker)), FC::Reset);
    return {work.player, defusing, refresh, build("9", doing, defusing, work), build("8", cat(name, " ", doing), defusing, work)};
}

// The C4 can still be planted when the round is decided, but then it is nobody else's business.
bool matters(Room& room) {
    auto phase = room.phases().getPhase().phaseId();
    return !room.phases().isPhaseTransitioning() && (phase == BombPlantPhaseEnum::Action || phase == BombPlantPhaseEnum::C4Planted);
}

// Who is at it now; nullptr: nobody.
Player* workerOf(std::optional<C4Work> const& work) {
    if (!work) return nullptr;
    auto* worker = findPlayer(work->player);
    return worker && MemberManager::isFighting(*worker) ? worker : nullptr;
}

bool maySee(Player const& viewer, Player const& worker) {
    if (!MemberManager::includePlayer(viewer)) return false;
    return MemberManager::isWatching(viewer) || MemberManager::getPlayerTeam(viewer) == MemberManager::getPlayerTeam(worker);
}

void update(Room& room) {
    auto&       c4     = room.c4().getHandler();
    auto const  work   = c4.work();
    auto*       worker = workerOf(work);
    auto        shown  = gShown.find(room.id());
    if (worker) {
        bool defusing = c4.stateTag() == C4StateEnum::Planted;
        auto refresh  = scheduler().currentTick() / TopBar::REFRESH;
        if (shown == gShown.end() || shown->second.worker != work->player || shown->second.defusing != defusing
            || shown->second.refresh != refresh)
            shown = gShown.insert_or_assign(room.id(), build(*worker, defusing, *work, refresh)).first;
    } else if (shown == gShown.end()) {
        return;
    }
    bool forOthers = worker && matters(room);
    for (auto* player : room.present()) {
        if (BotManager::isBot(*player)) continue;
        if (player == worker) HudDriver::setLead(*player, shown->second.own);
        else HudDriver::setLead(*player, forOthers && maySee(*player, *worker) ? shown->second.teammate : std::string());
    }
    if (!worker) gShown.erase(shown);
}
} // namespace

void init() {
    gSubs.add(events::tick(), [] {
        for (auto* room : Rooms::all()) update(*room);
    });
} // not phaseTicked(): there is none for some ticks when the phase changes

void shutdown() {
    gSubs.clear();
    gShown.clear();
}

} // namespace xbf::game::C4Progress
