#include "xbf/game/core/players/SprintLock.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/Room.h"

namespace xbf::game::SprintLock {

namespace {
constexpr float MATCH_HUNGER   = 6.0f;
constexpr float LOBBY_HUNGER   = 20.0f;
constexpr int   CHECK_INTERVAL = 10; // jumping, respawning and joining change the bar

TaskId task = kNoTask;

void hold() {
    for (auto* player : allPlayers()) setFood(*player, Rooms::of(*player).phases().inLobby() ? LOBBY_HUNGER : MATCH_HUNGER, 0.0f);
}
} // namespace

void init() {
    task = scheduler().runInterval(hold, CHECK_INTERVAL);
}

void shutdown() {
    if (task != kNoTask) scheduler().clearRun(task);
    task = kNoTask;
}

} // namespace xbf::game::SprintLock
