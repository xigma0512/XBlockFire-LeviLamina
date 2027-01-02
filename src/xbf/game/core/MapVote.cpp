#include "xbf/game/core/MapVote.h"

#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <map>
#include <utility>

namespace xbf::game::MapVote {

namespace {
constexpr int         OPEN_AFTER = 5 * 20; // of the results
constexpr int         AFTERWARDS = 20;     // between the vote and the end of the match
constexpr std::size_t OFFERED    = 3;

struct Vote {
    std::vector<int>        maps;
    std::map<PlayerId, int> votes; // the map of each
    std::uint64_t           number  = 0;     // tasks of an earlier vote do nothing
    bool                    open    = false; // taking votes
    int                     seconds = 0;
};

Subs                    gSubs;
std::map<RoomId, Vote>  gVotes;
std::uint64_t           gNumber = 0;

std::size_t randomIndex(std::size_t size) { return std::min((std::size_t)(math::random() * (double)size), size - 1); }

Vote* current(RoomId room, std::uint64_t number) {
    auto it = gVotes.find(room);
    return it == gVotes.end() || it->second.number != number ? nullptr : &it->second;
}

void start(RoomId id) {
    gVotes.erase(id);
    int  seconds = MatchSettings::get().rooms.voteSeconds;
    auto players = Rooms::get(id).players();
    if (seconds <= 0 || std::ranges::all_of(players, [](Player* player) { return isSimulated(*player); })) return;

    std::vector<int> pool = MatchSettings::get().mapRotation;
    if (pool.size() < OFFERED + 1) {
        pool.clear();
        for (auto const& [map, type] : MapRegister::availableMaps()) pool.push_back(map);
    }
    std::erase(pool, Rooms::get(id).gameMapId());
    if (pool.size() < 2) return;

    Vote vote{.number = ++gNumber, .seconds = seconds};
    while (!pool.empty() && vote.maps.size() < OFFERED) {
        auto at = randomIndex(pool.size());
        vote.maps.push_back(pool[at]);
        pool.erase(pool.begin() + (std::ptrdiff_t)at);
    }
    gVotes[id] = std::move(vote);

    scheduler().runTimeout(
        [id, number = gNumber] {
            if (auto* vote = current(id, number)) {
                vote->open = true;
                gameEvents::mapVoteOpened().emit(id);
            }
        },
        OPEN_AFTER
    );
    scheduler().runTimeout(
        [id, number = gNumber] {
            if (auto* vote = current(id, number)) {
                vote->open = false;
                gameEvents::mapVoteClosed().emit(id);
            }
        },
        OPEN_AFTER + seconds * 20
    );
}
} // namespace

void init() {
    gSubs.add(gameEvents::matchFinished(), [](MatchFinishedEvent const& match) { start(match.room); });
    gSubs.add(gameEvents::matchStopped(), [](RoomId room) { gVotes.erase(room); });
    gSubs.add(gameEvents::leavingRoom(), [](Player& player) {
        auto it = gVotes.find(MemberManager::roomOf(player));
        if (it != gVotes.end()) it->second.votes.erase(idOf(player));
    });
}

void shutdown() {
    gSubs.clear();
    gVotes.clear();
}

int ticksNeeded(RoomId room) {
    auto it = gVotes.find(room);
    return it == gVotes.end() ? 0 : OPEN_AFTER + it->second.seconds * 20 + AFTERWARDS;
}

std::vector<Choice> choices(Player const& player) {
    auto it = gVotes.find(MemberManager::roomOf(player));
    if (it == gVotes.end() || !it->second.open) return {};
    auto const&         vote = it->second;
    auto                own  = vote.votes.find(idOf(player));
    std::vector<Choice> out;
    for (int map : vote.maps) {
        auto count = std::ranges::count_if(vote.votes, [map](auto const& entry) { return entry.second == map; });
        out.push_back({map, (int)count, own != vote.votes.end() && own->second == map});
    }
    return out;
}

bool cast(Player const& player, int map) {
    auto it = gVotes.find(MemberManager::roomOf(player));
    if (it == gVotes.end() || !it->second.open || !std::ranges::contains(it->second.maps, map)) return false;
    it->second.votes[idOf(player)] = map;
    return true;
}

std::optional<int> takeResult(RoomId room) {
    auto it = gVotes.find(room);
    if (it == gVotes.end()) return std::nullopt;
    Vote vote = std::move(it->second);
    gVotes.erase(it);

    std::vector<int> best;
    long long        most = -1;
    for (int map : vote.maps) {
        auto count = std::ranges::count_if(vote.votes, [map](auto const& entry) { return entry.second == map; });
        if (count > most) {
            most = count;
            best.clear();
        }
        if (count == most) best.push_back(map);
    }
    return best[randomIndex(best.size())];
}

} // namespace xbf::game::MapVote
