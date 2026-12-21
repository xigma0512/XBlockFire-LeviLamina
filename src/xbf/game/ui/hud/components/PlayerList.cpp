#include "xbf/game/ui/hud/components/PlayerList.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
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

// "" for a player without a connection (test bots).
std::string pingText(Player const& player) {
    static std::unordered_map<PlayerId, std::optional<int>> pings;
    static std::uint64_t                                    sampledAt = 0;

    auto now = scheduler().currentTick();
    if (pings.empty() || now >= sampledAt + PING_INTERVAL || now < sampledAt) {
        pings.clear();
        for (auto* p : allPlayers()) pings[idOf(*p)] = pingOf(*p);
        sampledAt = now;
    }

    auto it = pings.find(idOf(player));
    if (it == pings.end() || !it->second) return {};
    int  ping  = *it->second;
    auto color = ping < 80 ? FC::Green : ping < 150 ? FC::Yellow : FC::Red;
    return cat(" ", color, std::to_string(ping), "ms");
}

int statOf(std::string const& name, char const* stat) { return (int)variableNumber(name + "." + stat, 0); }

struct Entry {
    std::string name;
    int         kills;
    int         deaths;
    std::string ping;
};

std::vector<Entry> sortPlayers(std::vector<Player*> const& players) {
    std::vector<Entry> sorted;
    for (auto* p : players) {
        auto name = nameOf(*p);
        sorted.push_back({name, statOf(name, "kills"), statOf(name, "deaths"), pingText(*p)});
    }
    std::stable_sort(sorted.begin(), sorted.end(), [](Entry const& a, Entry const& b) {
        if (b.kills != a.kills) return b.kills < a.kills; // kB - kA < 0 => a first when a.kills > b.kills
        return localeCompare(a.name, b.name) < 0;
    });
    return sorted;
}

std::string formatLine(Entry const& e, char const* color, bool showKD) {
    std::string text = cat(FC::Gray, "- ", color, e.name);
    if (showKD) text += cat(FC::Gray, "[", std::to_string(e.kills), "/", std::to_string(e.deaths), "]");
    return text + e.ping;
}

} // namespace

std::vector<std::string> format(bool showKD) {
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

    for (auto const& e : sortedDefenders) lines.push_back(formatLine(e, teamColor(TeamEnum::Defender), showKD));
    for (auto const& e : sortedAttackers) lines.push_back(formatLine(e, teamColor(TeamEnum::Attacker), showKD));

    for (auto* p : spectators) lines.push_back(cat(FC::Gray, "- ", nameOf(*p), pingText(*p)));

    return lines;
}

} // namespace xbf::game::PlayerList
