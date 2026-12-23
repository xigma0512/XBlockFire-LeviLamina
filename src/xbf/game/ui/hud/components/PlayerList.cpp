#include "xbf/game/ui/hud/components/PlayerList.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <format>
#include <optional>
#include <unordered_map>

namespace xbf::game::PlayerList {

namespace {

// Approximation of String.prototype.localeCompare for names: case-insensitive first, lowercase before uppercase.
int localeCompare(std::string const& a, std::string const& b) {
    size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; i++) {
        int ca = std::tolower((unsigned char)a[i]);
        int cb = std::tolower((unsigned char)b[i]);
        if (ca != cb) return ca < cb ? -1 : 1;
    }
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) return std::islower((unsigned char)a[i]) ? -1 : 1;
    }
    return 0;
}

constexpr int PING_INTERVAL = 2 * 20; // ticks; every change is a new sidebar line

std::string pingTag(Player const& player) {
    static std::unordered_map<PlayerId, std::optional<int>> pings;
    static std::uint64_t                                    sampledAt = 0;

    auto now = scheduler().currentTick();
    if (pings.empty() || now >= sampledAt + PING_INTERVAL || now < sampledAt) {
        pings.clear();
        for (auto* p : allPlayers()) pings[idOf(*p)] = pingOf(*p);
        sampledAt = now;
    }

    auto it = pings.find(idOf(player));
    if (it == pings.end() || !it->second) {
        return cat(FC::Gray, BotManager::isBot(player) ? "[BOT] " : "[--] ");
    }
    int  ping  = *it->second;
    auto color = ping < 80 ? FC::Green : ping < 150 ? FC::Yellow : FC::Red;
    return cat(FC::Gray, "[", color, std::to_string(ping), "ms", FC::Gray, "] ");
}

struct Entry {
    std::string        name;
    std::string        ping;
    MatchStats::Record stats;
};

std::vector<Entry> sortPlayers(std::vector<Player*> const& players) {
    std::vector<Entry> sorted;
    for (auto* p : players) {
        auto name = nameOf(*p);
        sorted.push_back({name, pingTag(*p), MatchStats::get(name)});
    }
    std::stable_sort(sorted.begin(), sorted.end(), [](Entry const& a, Entry const& b) {
        if (a.stats.kills != b.stats.kills) return a.stats.kills > b.stats.kills;
        return localeCompare(a.name, b.name) < 0;
    });
    return sorted;
}

std::string formatLine(Entry const& e, char const* color, bool showKDA) {
    std::string text = cat(e.ping, color, e.name);
    if (showKDA) text += std::format(" {}[{}/{}/{}]", FC::Gray, e.stats.kills, e.stats.deaths, e.stats.assists);
    return text;
}

} // namespace

std::vector<std::string> format(bool showKDA) {
    auto attackers  = MemberManager::getPlayers({.team = TeamEnum::Attacker});
    auto defenders  = MemberManager::getPlayers({.team = TeamEnum::Defender});
    auto spectators = MemberManager::getPlayers({.team = TeamEnum::Spectator});

    size_t playerNum = attackers.size() + defenders.size() + spectators.size();
    std::vector<std::string> lines{
        "",
        cat(FC::White, L::translate("hud.sidebar.players", cat(FC::Yellow, std::to_string(playerNum)))),
    };

    auto sortedDefenders = sortPlayers(defenders);
    auto sortedAttackers = sortPlayers(attackers);

    for (auto const& e : sortedDefenders) lines.push_back(formatLine(e, teamColor(TeamEnum::Defender), showKDA));
    for (auto const& e : sortedAttackers) lines.push_back(formatLine(e, teamColor(TeamEnum::Attacker), showKDA));

    for (auto* p : spectators) lines.push_back(cat(pingTag(*p), FC::Gray, nameOf(*p)));

    return lines;
}

} // namespace xbf::game::PlayerList
