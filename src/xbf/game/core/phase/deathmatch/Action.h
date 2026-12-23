#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/api/Signal.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/player/TeamEnum.h"

#include <cstdint>
#include <map>

namespace xbf::game {

// Respawn tasks are keyed by PlayerId.
class DeathmatchActionPhase final : public IPhaseHandler {
public:
    ~DeathmatchActionPhase() override;

    [[nodiscard]] std::string_view phaseId() const override { return DeathmatchPhaseEnum::Action; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void on_entry() override;
    void on_running() override;
    void on_exit() override;

    // Called by DeathmatchMode::onPlayerDeath while this phase is active.
    void queueRespawn(Player& player);
    void cancelRespawn(PlayerId playerId);

private:
    struct RespawnTask {
        TaskId countdownTaskId;
        TaskId respawnTaskId;
    };

    void cleanup();
    void clearRespawnTask(RespawnTask const& task);
    void showRespawnCountdown(Player& player, int remainingTicks);
    void respawn(PlayerId playerId);
    // Players who got into a team after the start.
    void respawnNewMembers();
    void scheduleClearShopItem(PlayerId playerId);
    // Hands out a thrown grenade again, THROWABLE_COOLDOWN after it left its slot.
    void restockThrowables();
    void transitions();
    void finish(TeamEnum winner);

    int mCurrentTick = DeathmatchConfig::ACTION_TIME;

    std::map<PlayerId, RespawnTask> mRespawnTasks;
    // Every pending "remove the shop feather" timeout.
    std::map<PlayerId, TaskId> mClearShopItemTasks;
    // Hotbar slot of every thrown throwable -> tick it comes back.
    std::map<PlayerId, std::map<int, std::uint64_t>> mThrowableCooldowns;
    SubscriptionId                                   mPlayerLeaveSub = 0;
};

} // namespace xbf::game
