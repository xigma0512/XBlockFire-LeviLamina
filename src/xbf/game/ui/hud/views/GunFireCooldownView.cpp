#include "xbf/game/ui/hud/views/GunFireCooldownView.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/util/Lifetime.h"

#include <algorithm>
#include <memory>
#include <unordered_map>

namespace xbf::game::GunFireCooldownView {

namespace {
constexpr int XP_BAR_MAX_AT_LEVEL_ZERO = 7;

struct FireCooldownState {
    int    originalTotalXp;
    TaskId taskId;
    int    shownXp = -1;
};

std::unordered_map<PlayerId, FireCooldownState> gStates;
Subs                                            gSubs;
SubscriptionId                                  gGunFiredSub = 0;

void setExperienceBarProgress(Player& player, FireCooldownState& state, double progress) {
    double clampedProgress = std::max(0.0, std::min(1.0, progress));
    int    displayXp       = (int)math::jsRound(clampedProgress * XP_BAR_MAX_AT_LEVEL_ZERO);
    if (displayXp == state.shownXp) return;
    state.shownXp = displayXp;

    resetLevel(player);
    if (displayXp > 0) addExperience(player, displayXp);
}

void restoreExperience(Player& player, int totalXp) {
    resetLevel(player);
    if (totalXp > 0) addExperience(player, totalXp);
}

void startProgress(Player& player, double duration, bool raise) {
    PlayerId id = idOf(player);

    auto existing = gStates.find(id);
    if (existing != gStates.end()) scheduler().clearRun(existing->second.taskId);

    int      originalTotalXp = existing != gStates.end() ? existing->second.originalTotalXp : totalXp(player);
    int64_t  startMs         = preciseClock::nowMs();

    auto taskIdHolder = std::make_shared<TaskId>(kNoTask);
    *taskIdHolder     = scheduler().runInterval(
        [id, duration, raise, startMs, originalTotalXp, taskIdHolder] {
            auto* p  = findPlayer(id);
            auto  it = gStates.find(id);
            if (!p || it == gStates.end()) return; // the leave handler ends the task

            double elapsed  = std::min((double)(preciseClock::nowMs() - startMs), duration);
            double progress = raise ? elapsed / duration : 1 - elapsed / duration;
            setExperienceBarProgress(*p, it->second, progress);

            if (elapsed >= duration) {
                restoreExperience(*p, originalTotalXp);
                scheduler().clearRun(*taskIdHolder);
                gStates.erase(it);
            }
        },
        1
    );

    gStates[id] = FireCooldownState{originalTotalXp, *taskIdHolder};
    TaskId taskId = *taskIdHolder;
    scheduler().run([id, taskId] {
        auto it = gStates.find(id);
        if (it == gStates.end() || it->second.taskId != taskId) return;
        auto* p = findPlayer(id);
        if (!p) return;
        setExperienceBarProgress(*p, it->second, 1);
    });
}
} // namespace

void init() {
    gGunFiredSub = gameEvents::gunFired().subscribe([](GunFiredEvent const& ev) {
        if (ev.fireMode == FireModeEnum::FullyAuto) return;

        auto* shooter = findPlayer(ev.shooter);
        if (!shooter) return;
        startProgress(*shooter, ev.fireRate, false);
    });

    gSubs.add(events::playerLeave(), [](Player& player) {
        auto it = gStates.find(idOf(player));
        if (it == gStates.end()) return;
        scheduler().clearRun(it->second.taskId);
        restoreExperience(player, it->second.originalTotalXp); // now: it is saved with the player
        gStates.erase(it);
    });
}

void shutdown() {
    gSubs.clear();
    if (gGunFiredSub) gameEvents::gunFired().unsubscribe(gGunFiredSub);
    gGunFiredSub = 0;
    for (auto const& [id, state] : gStates) {
        if (auto* player = findPlayer(id)) restoreExperience(*player, state.originalTotalXp);
    }
    gStates.clear();
}

void startRaise(Player& player, double duration) { startProgress(player, duration, true); }

} // namespace xbf::game::GunFireCooldownView
