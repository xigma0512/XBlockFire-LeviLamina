#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/api/Signal.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/core/phase/IPhaseHandler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/player/TeamEnum.h"

#include <cstdint>
#include <map>
#include <optional>

namespace xbf::game {

// Respawn tasks are keyed by PlayerId.
class DeathmatchActionPhase final : public IPhaseHandler {
public:
    ~DeathmatchActionPhase() override;

    [[nodiscard]] std::string_view phaseId() const override { return DeathmatchPhaseEnum::Action; }
    [[nodiscard]] int              currentTick() const override { return mCurrentTick; }

    void attach(Room& room) override {
        IPhaseHandler::attach(room);
        mCurrentTick = DeathmatchConfig::matchTime(room.rules().deathmatch);
    }
    void on_entry() override;
    void on_running() override;
    void on_exit() override;

    // Called by DeathmatchMode::onPlayerDeath while this phase is active.
    void queueRespawn(Player& player);
    void cancelRespawn(PlayerId playerId);
    // nullopt: not waiting.
    [[nodiscard]] std::optional<int> ticksUntilRespawn(PlayerId playerId) const;

    // For SHOP_TIME after the start and after every respawn.
    [[nodiscard]] bool isShopOpen(PlayerId playerId) const { return mShopTasks.contains(playerId); }

private:
    struct RespawnTask {
        TaskId        id;
        std::uint64_t tick;
    };

    void cleanup();
    void respawn(PlayerId playerId);
    // Players who got into a team after the start.
    void respawnNewMembers();
    void openShop(PlayerId playerId);
    void closeShop(PlayerId playerId);
    void transitions();
    void finish(TeamEnum winner);

    int mCurrentTick = 0;

    std::map<PlayerId, RespawnTask> mRespawnTasks;
    // The end of the shop time of everyone who can use the shop.
    std::map<PlayerId, TaskId> mShopTasks;
    SubscriptionId             mPlayerLeaveSub = 0;
    SubscriptionId             mRoomLeaveSub = 0;
};

} // namespace xbf::game
