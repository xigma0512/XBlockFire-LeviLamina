#pragma once

#include "check.h"
#include "fake/FakeApi.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/Stopped.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Variable.h"

#include <string>
#include <utility>

namespace check {

inline std::string phase() { return std::string(xbf::game::PhaseManager::getPhase().phaseId()); }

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

// The plugin on a new server: from game::init() to game::shutdown().
struct Game {
    Game() {
        fake::reset();
        fake::enable();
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

inline int score(char const* team) { return (int)xbf::game::variableNumber(std::string(team) + "_score"); }

} // namespace check
