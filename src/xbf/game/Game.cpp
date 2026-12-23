#include "xbf/game/Game.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/xray/TeamXray.h"
#include "xbf/api/Actors.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/Property.h"
#include "mc/world/actor/player/Player.h"

#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/Combat.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/command/CommandRegistry.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/MatchCombatRules.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/mode/bombplant/BombPlantMode.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchMode.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/ContainerLock.h"
#include "xbf/game/player/PlayerChat.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/core/players/PlayerEntry.h"
#include "xbf/game/core/players/SprintLock.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/ui/hud/components/KillFeed.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/hud/views/GunFireCooldownView.h"
#include "xbf/game/ui/Ui.h"
#include "xbf/api/Performance.h"
#include "xbf/game/util/Variable.h"
#include "xbf/game/world/WorldSetup.h"

namespace xbf::game {

// Order: combat -> core -> player -> world -> command -> ui.
void init() {
    // ---- base services ----
    HudDriver::init();
    Performance::init();

    // ---- combat ----
    InvincibilitySystem::init();
    Combat::init(matchCombatRules());
    GunFireCooldownView::init();
    DroppedWeapons::init();

    // ---- core ----
    // Must run before the first gameroom() call
    // (first PhaseManager tick).
    registerBombPlantMode();
    registerDeathmatchMode();
    LoadoutManager::init();
    C4Manager::init();
    LateShop::init();
    PhaseManager::init();

    // ---- player ----
    PlayerDeathHandler::init();
    PlayerChat::init();
    PlayerEntry::init();
    BotManager::init(); // test bots (SimulatedPlayers)
    SprintLock::init();
    ContainerLock::init();

    // ---- world ----
    WorldSetup::init();

    // ---- command / ui ----
    CommandRegistry::init();
    Ui::init(); // shop listener, lobby menu listener, WeaponView

    // Team x-ray.
    xray::init(
        [](Player& p) {
            if (!MemberManager::includePlayer(p)) return xray::Team::None;
            switch (MemberManager::getPlayerTeam(p)) {
            case TeamEnum::Attacker: return xray::Team::Attacker;
            case TeamEnum::Defender: return xray::Team::Defender;
            default: return xray::Team::None;
            }
        },
        [](Player& p) { return prop::isAlive(p).value_or(false); },
        // Attackers see the planted / dropped C4 through walls.
        [](Player& viewer) {
            auto* c4   = C4Manager::entity();
            bool  sees = c4 && MemberManager::includePlayer(viewer) && MemberManager::getPlayerTeam(viewer) == TeamEnum::Attacker
                     && dimensionOf(*c4) == dimensionOf(viewer);
            return sees ? std::vector<Actor*>{c4} : std::vector<Actor*>{};
        }
    );
}

void shutdown() {
    BotManager::shutdown(); // first: bots leave through the normal leave handlers while they still exist
    xray::shutdown();
    WorldSetup::shutdown();
    ContainerLock::shutdown();
    SprintLock::shutdown();
    PlayerEntry::shutdown();
    PlayerChat::shutdown();
    PlayerDeathHandler::shutdown();
    PhaseManager::shutdown();
    LateShop::shutdown();
    C4Manager::shutdown();
    LoadoutManager::shutdown();
    resetGameRoom();
    GameModeRegistry::clear();
    Ui::shutdown();
    CommandRegistry::shutdown();
    GunFireCooldownView::shutdown();
    DroppedWeapons::shutdown(); // before Combat: removes the dropped guns' actors
    Combat::shutdown();
    InvincibilitySystem::shutdown();
    Performance::shutdown();
    KillFeed::shutdown();
    HudDriver::shutdown();
    UiStateManager::clearState();
    resetVariables();
    scheduler().clearAll();
    preciseClock::scheduler().clearAll();
}

} // namespace xbf::game
