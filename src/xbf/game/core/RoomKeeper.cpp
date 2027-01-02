#include "xbf/game/core/RoomKeeper.h"

#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/RoomControl.h"
#include "xbf/game/core/phase/Stopped.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/world/MapRegister.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace xbf::game::RoomKeeper {

namespace {
constexpr int INTERVAL = 20; // ticks

Subs   gSubs;
TaskId gTask = kNoTask;

bool hasPeopleOnline(Room& room) {
    return std::ranges::any_of(room.players(), [](Player* player) { return !isSimulated(*player); });
}

bool gameOver(Room& room) { return room.phases().getPhase().phaseId().ends_with(".gameover"); }

void removeBots(Room& room) {
    std::vector<std::string> names;
    for (auto* player : room.players())
        if (BotManager::isBot(*player)) names.push_back(nameOf(*player));
    for (auto const& name : names) BotManager::remove(name);
}

// A match that everybody has left is not played to its end by the bots.
bool stopWhenDeserted(Room& room) {
    if (!MatchSettings::get().rooms.autoBots || !room.phases().matchRunning() || room.phases().isPhaseTransitioning()
        || gameOver(room) || !isEmpty(room))
        return false;
    xbf::logger().info("Room {}: nobody is left, the match ends", room.id() + 1);
    room.phases().updatePhase(std::make_unique<StoppedPhase>());
    return true;
}

int randomMap() {
    std::vector<int> pool = MatchSettings::get().mapRotation;
    if (pool.empty())
        for (auto const& [id, map] : MapRegister::availableMaps()) pool.push_back(id);
    auto index = (size_t)(math::random() * (double)pool.size());
    return pool[std::min(index, pool.size() - 1)];
}

// One room of each mode that waits and has a place.
void keepRoomsOpen() {
    auto const& rules = MatchSettings::get().rooms;
    if (!rules.autoRooms) return;
    // Between two phases a room says neither.
    if (std::ranges::any_of(Rooms::all(), [](Room* room) { return room->phases().isPhaseTransitioning(); })) return;

    for (auto mode : kAllGameModes) {
        std::vector<Room*> joinable;
        for (auto* room : Rooms::all())
            if (room->gameMode() == mode && !room->phases().matchRunning()
                && MemberManager::people(room->id()).total() < rules.maxPlayers)
                joinable.push_back(room);

        if (joinable.empty()) {
            if (auto* room = RoomControl::open(mode, randomMap())) {
                room->setOpenedByItself();
                xbf::logger().info("Room {}: opened, {} on map {}", room->id() + 1, toString(mode), room->gameMapId());
            }
            continue;
        }
        for (auto left = joinable.size(); left > 1 && !joinable.empty(); joinable.pop_back()) {
            Room& room = *joinable.back();
            if (!room.openedByItself() || !isEmpty(room)) continue;
            xbf::logger().info("Room {}: closed, nobody needs it", room.id() + 1);
            RoomControl::close(room);
            --left;
        }
    }
}

void update() {
    auto rooms = Rooms::all(); // a copy: rooms are opened and closed
    for (auto* room : rooms) {
        if (stopWhenDeserted(*room)) continue;
        if (room->phases().matchRunning() && !room->phases().isPhaseTransitioning() && !gameOver(*room)) fillWithBots(*room);
    }
    keepRoomsOpen();
}
} // namespace

bool isEmpty(Room& room) { return !hasPeopleOnline(room) && MemberManager::people(room.id()).total() == 0; }

void fillWithBots(Room& room) {
    auto const& rules = MatchSettings::get().rooms;
    if (!rules.autoBots) return;

    constexpr TeamEnum SIDES[] = {TeamEnum::Attacker, TeamEnum::Defender};
    int                   people[2] = {0, 0};
    std::vector<Player*>  bots[2];
    for (auto* player : room.players()) {
        auto team = MemberManager::pendingTeam(*player).value_or(MemberManager::getPlayerTeam(*player));
        for (int side = 0; side < 2; ++side) {
            if (team != SIDES[side]) continue;
            if (BotManager::isBot(*player)) bots[side].push_back(player);
            else if (!isSimulated(*player)) ++people[side];
        }
    }

    int  target = std::max({rules.teamSize, people[0], people[1]});
    auto phase  = room.phases().getPhase().phaseId();
    // A deathmatch has no rounds to wait for; in bomb plant only the dead leave once the round is on.
    bool atOnce = room.gameMode() == GameModeEnum::Deathmatch || phase == BombPlantPhaseEnum::PreRoundStart
               || phase == BombPlantPhaseEnum::Buying;
    for (int side = 0; side < 2; ++side) {
        int excess = people[side] + (int)bots[side].size() - target;
        // The newest first.
        std::vector<std::string> leaving;
        for (auto it = bots[side].rbegin(); it != bots[side].rend() && (int)leaving.size() < excess; ++it)
            if (atOnce || !MemberManager::isFighting(**it)) leaving.push_back(nameOf(**it));
        for (auto const& name : leaving) BotManager::remove(name);
        for (; excess < 0; ++excess)
            if (!BotManager::add(SIDES[side], std::nullopt, room.id())) break;
    }
}

void init() {
    gTask = scheduler().runInterval(update, INTERVAL);
    gSubs.add(gameEvents::returningToLobby(), [](RoomId id) {
        if (!MatchSettings::get().rooms.autoBots) return;
        // Not in the middle of the change of phases, which is still busy with the players.
        scheduler().run([id] {
            auto* room = Rooms::find(id);
            if (room && !room->phases().matchRunning()) removeBots(*room);
        });
    });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSubs.clear();
}

} // namespace xbf::game::RoomKeeper
