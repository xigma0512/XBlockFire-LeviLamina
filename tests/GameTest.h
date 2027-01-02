#pragma once

#include "check.h"
#include "fake/FakeApi.h"

#include "xbf/api/Math.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/phase/Stopped.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"

#include <string>
#include <utility>

// The tests play in the first room; these keep the calls without one short.
namespace xbf::game {
inline Room& gameroom() { return Rooms::get(kFirstRoom); }
namespace BombPlantShopRules {
inline int pointLimit() { return pointLimit(gameroom()); }
} // namespace BombPlantShopRules
namespace TeamLists {
inline Names collect() { return collect(gameroom()); }
} // namespace TeamLists
} // namespace xbf::game

namespace check {

// As the admin commands do it: the tests play in the one room there is.
namespace GameRoomFactory {
inline void createRoom(xbf::game::GameModeEnum mode, int gameMapId) { xbf::game::gameroom().change(mode, gameMapId); }
} // namespace GameRoomFactory

namespace PhaseManager {
inline void updatePhase(std::unique_ptr<xbf::game::IPhaseHandler> next) { xbf::game::gameroom().phases().updatePhase(std::move(next)); }
inline xbf::game::IPhaseHandler& getPhase() { return xbf::game::gameroom().phases().getPhase(); }
inline bool isPhaseTransitioning() { return xbf::game::gameroom().phases().isPhaseTransitioning(); }
inline bool inLobby() { return xbf::game::gameroom().phases().inLobby(); }
inline bool matchRunning() { return xbf::game::gameroom().phases().matchRunning(); }
} // namespace PhaseManager

namespace C4Manager {
inline xbf::game::IC4StateHandler& getHandler() { return xbf::game::gameroom().c4().getHandler(); }
inline Actor*                      entity() { return xbf::game::gameroom().c4().entity(); }
inline void                        dropFrom(Player& player) { xbf::game::gameroom().c4().dropFrom(player); }
} // namespace C4Manager

inline void setVariable(std::string const& name, int value) { xbf::game::gameroom().variables().set(name, value); }
inline double variableNumber(std::string const& name, double fallback = 0.0) { return xbf::game::gameroom().variables().number(name, fallback); }

inline std::string phase() { return std::string(PhaseManager::getPhase().phaseId()); }

// Runs the server until this phase, e.g. "bombplant.action". False, with a message: not within `ticks`.
inline bool runUntil(std::string const& id, int ticks) {
    using namespace xbf::game;
    for (;; --ticks) {
        if (phase() == id && !PhaseManager::isPhaseTransitioning()) return true;
        if (ticks <= 0) break;
        fake::ticks();
    }
    std::cout << "    still in " << phase() << " instead of " << id << "\n";
    return false;
}

// The tests of the game are about one room that an admin runs: without the small lobby, without rooms and bots that come
// by themselves, without the vote, and with the countdown of autoStartPlayers alone. test_lobby_rooms.cpp is about those.
inline void oneRoomOnly(xbf::game::MatchSettings::Config& config) {
    auto& rooms         = config.rooms;
    rooms.lobby         = false;
    rooms.autoRooms     = false;
    rooms.autoBots      = false;
    rooms.adminOnlyXray = false;
    rooms.voteSeconds   = 0;
    rooms.minPlayers    = xbf::game::MatchSettings::RoomRules::MIN_PLAYERS.max;
    rooms.rejoinSeconds = xbf::game::MatchSettings::RoomRules::REJOIN.max;
}

// The plugin on a new server: from game::init() to game::shutdown().
struct Game {
    Game() {
        fake::reset();
        fake::setBaseConfig<xbf::game::MatchSettings::Config>("match.json", oneRoomOnly);
        fake::enable();
        xbf::game::BotBrain::setActive(false); // the tests of the bots switch it on
        fake::ticks(10);
    }
    ~Game() {
        fake::reset();
    }

    // As the admin commands do it.
    void setMode(xbf::game::GameModeEnum mode) {
        using namespace xbf::game;
        GameRoomFactory::createRoom(mode, gameroom().gameMapId());
        fake::ticks(10);
    }
    void start() {
        using namespace xbf::game;
        PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
    }
    void stop(bool restart) {
        using namespace xbf::game;
        PhaseManager::updatePhase(std::make_unique<StoppedPhase>(restart));
    }

    fake::Actor& attacker(std::string const& name) { return join(name, xbf::game::TeamEnum::Attacker); }
    fake::Actor& defender(std::string const& name) { return join(name, xbf::game::TeamEnum::Defender); }

private:
    fake::Actor& join(std::string const& name, xbf::game::TeamEnum team) {
        auto& player = fake::join(name);
        xbf::game::MemberManager::chooseTeam(player, team);
        return player;
    }
};

inline constexpr int SECOND = 20;

// On the server, but the client is still loading: nobody has been told that the player joined.
inline fake::Actor& beginToJoin(std::string const& name) {
    auto& player     = fake::of(*xbf::spawnSimulatedPlayer(name, fake::world().spawn));
    player.simulated = false;
    player.xuid      = "xuid of " + name;
    return player;
}

// Head shots with the pistol until the victim is dead. Crouched, where it has no random spread.
inline void shootDown(fake::Actor& shooter, fake::Actor& victim) {
    victim.pos       = xbf::math::add(shooter.pos, Vec3{0, 0, 2});
    shooter.sneaking = true;
    fake::select(shooter, 1);
    fake::ticks(1 * SECOND); // the gun is raised
    for (int shots = 0; shots < 12 && xbf::game::MemberManager::isFighting(victim); ++shots) {
        fake::aimAt(shooter, xbf::math::add(victim.pos, Vec3{0, 1.55f, 0}));
        fake::click(shooter);
        fake::ticks(SECOND / 2);
    }
    shooter.sneaking = false;
    fake::select(shooter, 2);
}

inline int score(char const* team) { return (int)variableNumber(std::string(team) + "_score"); }

} // namespace check

// The players of the one room, as the tests name them.
namespace xbf::game::MemberManager {
inline std::vector<Player*> getPlayers(PlayerOptions const& options = {}) { return getPlayers(kFirstRoom, options); }
inline void switchSides() { switchSides(kFirstRoom); }
} // namespace xbf::game::MemberManager

// The statistics of the one room under their old name.
// The rules are those of a room: here of the only one there is.
namespace xbf::game::MatchSettings {
inline void          beginMatch() { gameroom().beginMatch(); }
inline Config const& ofMatch() { return gameroom().rules(); }
} // namespace xbf::game::MatchSettings

namespace xbf::game::BombPlantConfig {
inline MatchSettings::BombPlantRules const& rules() { return gameroom().rules().bombPlant; }
} // namespace xbf::game::BombPlantConfig

namespace xbf::game::MatchRules {
inline bool isOvertime(int a, int d) { return isOvertime(BombPlantConfig::rules(), a, d); }
inline auto winner(int a, int d) { return winner(BombPlantConfig::rules(), a, d); }
inline bool switchesSides(int a, int d) { return switchesSides(BombPlantConfig::rules(), a, d); }
inline int  roundOfHalf(int a, int d) { return roundOfHalf(BombPlantConfig::rules(), a, d); }
inline bool overtimeBegins(int a, int d) { return overtimeBegins(BombPlantConfig::rules(), a, d); }
inline bool isFirstRound(int a, int d) { return isFirstRound(BombPlantConfig::rules(), a, d); }
} // namespace xbf::game::MatchRules

namespace xbf::game::EquipmentPointManager {
inline int getPointLimit(int a, int d) { return getPointLimit(BombPlantConfig::rules(), a, d); }
} // namespace xbf::game::EquipmentPointManager

namespace xbf::game::AreaEffectSystem {
inline void createSmoke(int dimension, Vec3 const& origin, int duration) { createSmoke(dimension, origin, duration, kFirstRoom); }
inline bool isSmokeBetween(int dimension, Vec3 const& a, Vec3 const& b) { return isSmokeBetween(dimension, a, b, kFirstRoom); }
inline auto burningPlaces(int dimension) { return burningPlaces(dimension, kFirstRoom); }
} // namespace xbf::game::AreaEffectSystem

namespace xbf::game::MatchStats {
inline Record get(std::string const& playerName) { return gameroom().stats().get(playerName); }
inline void   addDamage(Player& attacker, Player& victim, double damage) { gameroom().stats().addDamage(attacker, victim, damage); }
} // namespace xbf::game::MatchStats
