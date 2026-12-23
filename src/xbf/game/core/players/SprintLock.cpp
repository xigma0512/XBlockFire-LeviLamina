#include "xbf/game/core/players/SprintLock.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/phase/PhaseManager.h"

namespace xbf::game::SprintLock {

namespace {
constexpr float MATCH_HUNGER   = 6.0f;
constexpr float LOBBY_HUNGER   = 20.0f;
constexpr int   CHECK_INTERVAL = 10; // jumping, respawning and joining change the bar

TaskId task = kNoTask;

void hold(float hunger) {
    for (auto* player : allPlayers()) setFood(*player, hunger, 0.0f);
}
} // namespace

void init() {
    task = scheduler().runInterval([] { hold(PhaseManager::inLobby() ? LOBBY_HUNGER : MATCH_HUNGER); }, CHECK_INTERVAL);
}

void shutdown() {
    if (task != kNoTask) scheduler().clearRun(task);
    task = kNoTask;
}

} // namespace xbf::game::SprintLock
