#include "xbf/game/Game.h"

#include "xbf/api/Actors.h"
#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/game/core/drops/HealthPacks.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/Property.h"
#include "xbf/xray/TeamXray.h"
#include "mc/world/actor/player/Player.h"

#include "xbf/api/Performance.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/Combat.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/command/CommandRegistry.h"
#include "xbf/game/command/handlers/DebugWeapons.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/MapVote.h"
#include "xbf/game/core/RoomKeeper.h"
#include "xbf/game/core/SmallLobby.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/MatchCombatRules.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/mode/bombplant/BombPlantMode.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchMode.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/BlockLock.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/core/players/PlayerEntry.h"
#include "xbf/game/core/players/PlayerPush.h"
#include "xbf/game/core/players/SprintLock.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/core/record/MatchRecorder.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/PlayerChat.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/Ui.h"
#include "xbf/game/ui/hud/Hud.h"
#include "xbf/game/ui/hud/components/WatchHud.h"
#include "xbf/game/ui/hud/views/GunFireCooldownView.h"
#include "xbf/game/world/MapRegister.h"
#include "xbf/game/world/WorldSetup.h"

#include <algorithm>

namespace xbf::game {

namespace {
// Who watches a match sees through walls; with rooms.adminOnlyXray only an admin does.
bool seesAsSpectator(Player& player) {
    return MemberManager::isWatching(player) && (!MatchSettings::get().rooms.adminOnlyXray || isOperator(player));
}
} // namespace

// Order: combat -> core -> player -> world -> command -> ui.
void init() {
    // ---- base services ----
    Hud::init();
    Performance::init([] {
        // Of the first room that has a match, if any has one.
        auto const& rooms   = Rooms::all();
        auto        running = std::ranges::find_if(rooms, [](Room* room) { return room->phases().matchRunning(); });
        Room&       room    = running != rooms.end() ? **running : Rooms::get(kFirstRoom);
        Hitch::Scene scene{room.phases().matchRunning(), std::string(room.phases().getPhase().phaseId())};
        for (auto* player : allPlayers()) ++(isSimulated(*player) ? scene.bots : scene.players);
        return scene;
    });
    MatchSettings::load();

    // ---- combat ----
    InvincibilitySystem::init();
    Combat::init(matchCombatRules());
    GunFireCooldownView::init();
    DroppedWeapons::init();
    HealthPacks::init();

    // ---- core ----
    // Must run before the first Rooms use
    // (first PhaseRunner tick).
    registerBombPlantMode();
    registerDeathmatchMode();
    Rooms::createFirst();
    LoadoutManager::init();
    for (auto* room : Rooms::all()) room->c4().init();
    LateShop::init();
    for (auto* room : Rooms::all()) room->phases().init();
    MatchRecorder::init();
    MapVote::init();
    SmallLobby::init();
    RoomKeeper::init();

    // ---- player ----
    PlayerDeathHandler::init();
    BodyPlacement::init();
    PlayerChat::init();
    TeammateView::init(); // before PlayerEntry: both listen to playerJoin
    PlayerEntry::init();
    LobbyInventory::init();
    BotManager::init(); // test bots (SimulatedPlayers)
    BotBrain::init();
    SprintLock::init();
    BlockLock::init();
    PlayerPush::init();

    // ---- world ----
    // Mods are enabled before the first tick. Never cleared: after a disable the level still ticks, and a ladder dropped
    // then is lost in the saved world.
    MapRegister::holdLadders();
    WorldSetup::init();

    // ---- command / ui ----
    CommandRegistry::init();
    DebugWeaponCommand::init();
    WatchHud::init(); // after TeammateView: every tick it shows whom the players see from that tick on
    Ui::init(); // shop listener, lobby menu listener, WeaponView

    // Team x-ray.
    xray::init(
        [](Player& p) {
            if (!MemberManager::includePlayer(p)) return xray::Team::None;
            switch (MemberManager::getPlayerTeam(p)) {
            case TeamEnum::Attacker: return xray::Team::Attacker;
            case TeamEnum::Defender: return xray::Team::Defender;
            default: return seesAsSpectator(p) ? xray::Team::Spectator : xray::Team::None;
            }
        },
        [](Player& p) { return prop::isAlive(p).value_or(false); },
        // Attackers and the spectators of above see the planted / dropped C4 through walls.
        [](Player& viewer) {
            auto* c4   = Rooms::of(viewer).c4().entity();
            bool  sees = c4 && MemberManager::includePlayer(viewer) && dimensionOf(*c4) == dimensionOf(viewer)
                     && (MemberManager::getPlayerTeam(viewer) == TeamEnum::Attacker || seesAsSpectator(viewer));
            return sees ? std::vector<Actor*>{c4} : std::vector<Actor*>{};
        },
        // Whom a viewer may see is also seen in and behind smoke, as if behind a wall.
        [](Player& viewer, Vec3 const& from, Vec3 const& to) {
            return AreaEffectSystem::isSmokeBetween(dimensionOf(viewer), from, to, MemberManager::roomOf(viewer));
        },
        [](Player& p) { return (int)MemberManager::roomOf(p); }
    );
}

void shutdown() {
    MatchRecorder::shutdown(); // first: the match as it is now
    BotBrain::shutdown();
    RoomKeeper::shutdown(); // before the bots leave: it would fill the teams again
    BotManager::shutdown(); // before the rest: bots leave through the normal leave handlers while they still exist
    xray::shutdown();
    WorldSetup::shutdown();
    PlayerPush::shutdown();
    BlockLock::shutdown();
    SprintLock::shutdown();
    LobbyInventory::shutdown();
    SmallLobby::shutdown();
    MapVote::shutdown();
    PlayerEntry::shutdown();
    PlayerChat::shutdown();
    TeammateView::shutdown();
    PlayerDeathHandler::shutdown();
    BodyPlacement::shutdown();
    for (auto* player : allPlayers()) setInputPermission(*player, "lateral_movement", true); // off in the freeze time
    for (auto* room : Rooms::all()) room->phases().shutdown();
    LateShop::shutdown();
    for (auto* room : Rooms::all()) room->c4().shutdown();
    LoadoutManager::shutdown();
    Rooms::shutdown();
    GameModeRegistry::clear();
    Ui::shutdown();
    WatchHud::shutdown();
    DebugWeaponCommand::shutdown();
    CommandRegistry::shutdown();
    GunFireCooldownView::shutdown();
    HealthPacks::shutdown();
    DroppedWeapons::shutdown(); // before Combat: removes the dropped guns' actors
    Combat::shutdown();
    InvincibilitySystem::shutdown();
    Performance::shutdown();
    Hud::shutdown();
    scheduler().clearAll();
    preciseClock::scheduler().clearAll();
}

} // namespace xbf::game
