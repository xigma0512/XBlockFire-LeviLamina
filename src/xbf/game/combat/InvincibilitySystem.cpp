#include "xbf/game/combat/InvincibilitySystem.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/util/Format.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>
#include <map>

namespace xbf::game::InvincibilitySystem {

namespace {
struct InvincibilityState {
    int64_t startTick;
    int64_t expireTick;
};

std::map<std::string, InvincibilityState> invinciblePlayers;
TaskId                                    gTask = kNoTask;

int64_t now() { return (int64_t)scheduler().currentTick(); }

std::string formatText(InvincibilityState const& state, int64_t remainingTicks) {
    int64_t totalTicks         = std::max<int64_t>(1, state.expireTick - state.startTick);
    int64_t safeRemainingTicks = std::max<int64_t>(0, std::min(totalTicks, remainingTicks));
    int64_t elapsedTicks       = totalTicks - safeRemainingTicks;

    return L::translate("hud.invincible") + "\n" + progressBar((double)totalTicks, (double)elapsedTicks, 30);
}

void update() {
    for (auto it = invinciblePlayers.begin(); it != invinciblePlayers.end();) {
        int64_t remainingTicks = it->second.expireTick - now();
        if (remainingTicks <= 0) {
            it = invinciblePlayers.erase(it);
            continue;
        }

        auto* player = findPlayerByName(it->first);
        if (player) { // WeaponView runs later and replaces it by its own line for a gun
            gameEvents::playerHint().emit({*player, formatText(it->second, remainingTicks), 2});
        }
        ++it;
    }
}
} // namespace

void init() {
    gTask = scheduler().runInterval(update, 1);
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    invinciblePlayers.clear();
}

void setInvincible(Player const& player, int ticks) {
    invinciblePlayers[nameOf(player)] = InvincibilityState{now(), now() + ticks};
}

bool isInvincible(Player const& player) {
    auto it = invinciblePlayers.find(nameOf(player));
    if (it == invinciblePlayers.end()) return false;

    if (now() > it->second.expireTick) {
        invinciblePlayers.erase(it);
        return false;
    }
    return true;
}

std::optional<std::string> getInvincibilityText(Player const& player) {
    auto it = invinciblePlayers.find(nameOf(player));
    if (it == invinciblePlayers.end()) return std::nullopt;

    int64_t remainingTicks = it->second.expireTick - now();
    if (remainingTicks <= 0) {
        invinciblePlayers.erase(it);
        return std::nullopt;
    }
    return formatText(it->second, remainingTicks);
}

} // namespace xbf::game::InvincibilitySystem
