#include "xbf/game/core/bots/BotTeam.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace xbf::game::BotTeam {

namespace {
constexpr int REMEMBERS = 160; // ticks

std::map<std::pair<RoomId, TeamEnum>, std::vector<Contact>> gContacts;

std::uint64_t now() { return scheduler().currentTick(); }
} // namespace

void report(Player& teammate, Player& enemy, Vec3 const& enemyAt) {
    auto     team = MemberManager::getPlayerTeam(teammate);
    PlayerId id = idOf(teammate), enemyId = idOf(enemy);
    RoomId   room = MemberManager::roomOf(teammate);
    if (!MemberManager::isFighting(teammate) || MemberManager::getPlayerTeam(enemy) == team || MemberManager::roomOf(enemy) != room) return;
    auto& list = gContacts[{room, team}];
    auto  it   = std::ranges::find_if(list, [&](Contact const& contact) { return contact.teammate == id && contact.enemy == enemyId; });
    if (it == list.end()) it = list.insert(it, Contact{.teammate = id, .enemy = enemyId, .at = {}, .enemyAt = {}, .since = now(), .last = 0});
    it->at      = location(teammate);
    it->enemyAt = enemyAt;
    it->last    = now();
}

std::vector<Contact> const& contacts(RoomId room, TeamEnum team) { return gContacts[{room, team}]; }

void update() {
    for (auto& [key, list] : gContacts)
        std::erase_if(list, [](Contact const& contact) {
            auto* enemy = findPlayer(contact.enemy);
            return now() > contact.last + REMEMBERS || !enemy || !MemberManager::isFighting(*enemy);
        });
}

void clear(RoomId room) {
    std::erase_if(gContacts, [room](auto const& entry) { return entry.first.first == room; });
}

int enemiesNear(RoomId room, TeamEnum team, Vec3 const& place, double radius) {
    std::set<PlayerId> enemies;
    for (auto const& contact : gContacts[{room, team}])
        if (math::distance(contact.enemyAt, place) <= radius || math::distance(contact.at, place) <= radius) enemies.insert(contact.enemy);
    return (int)enemies.size();
}

} // namespace xbf::game::BotTeam
