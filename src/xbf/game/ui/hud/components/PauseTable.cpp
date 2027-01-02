#include "xbf/game/ui/hud/components/PauseTable.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/hud/components/PingText.h"
#include "xbf/game/ui/hud/components/Sidebar.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <map>
#include <optional>
#include <unordered_map>

namespace xbf::game::PauseTable {

namespace {
constexpr int UPDATE_INTERVAL = 10;     // ticks
constexpr int PING_INTERVAL   = 5 * 20; // ticks; every other ping is a new row for everybody

// How wide a name may be, in pixels, for each size of the letters (gen_pause.py NAME_SCALES); the last one takes the rest.
// The narrowest screens decide: the server does not know how wide the column is.
constexpr std::array NAME_WIDTHS{73, 97, 121};

std::unordered_map<PlayerId, std::vector<ListRow>> gShown;
std::unordered_map<PlayerId, std::optional<int>>   gPings;
std::map<RoomId, std::uint64_t>                    gUpdateAt, gPingAt; // next time
std::int64_t                                       gNextRow = 0;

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

// Without color codes and line breaks: it has one line and the color of its team.
std::string cleanName(Player& player) {
    constexpr std::string_view CODE = "§";
    auto                       name = nameOf(player);
    for (std::size_t at; (at = name.find(CODE)) != std::string::npos;) name.erase(at, CODE.size());
    std::erase_if(name, [](unsigned char c) { return c < 0x20; });
    // The client translates the rows, which takes the percent signs out.
    for (std::size_t at = 0; (at = name.find('%', at)) != std::string::npos;) name.replace(at, 1, "％");
    return name;
}

// 'a' = full size. Rather too wide: 6 px for a Latin letter of the default font, 10 for a Chinese one.
char sizeOf(std::string const& name) {
    int width = 0;
    for (unsigned char c : name) {
        if (c < 0x80 || (c >= 0xC0 && c < 0xE0)) width += 6;
        else if (c >= 0xE0) width += 10; // the first byte of a character, the others are below 0xC0
    }
    return (char)('a' + std::ranges::count_if(NAME_WIDTHS, [&](int fits) { return width > fits; }));
}

struct Ping {
    std::string color, text;
};

Ping pingOf(Player& player) {
    auto it    = gPings.find(idOf(player));
    auto known = BotManager::isBot(player) ? 0 : it != gPings.end() ? it->second : std::nullopt; // a bot has no connection
    if (!known) return {FC::Gray, "--"};
    int ping = PingText::rounded(*known);
    return {PingText::color(ping), std::to_string(ping)};
}

std::string number(int value) { return std::to_string(std::min(value, 999)); }

std::string gridRow(
    char kind, bool own, char size, std::string const& kills, std::string const& deaths, std::string const& assists, Ping const& ping,
    std::string const& name
) {
    return std::format(
        "{}{}{}{}{:>3}{}{:>3}{}{:>3}{}{:>4}{}", kind, own ? 'Y' : 'N', size, FC::White, kills, FC::White, deaths, FC::White, assists,
        ping.color, ping.text, name
    );
}

void addTeam(Room& room, std::vector<std::string>& out, char kind, TeamEnum team, Player& viewer) {
    struct Entry {
        Player*            player;
        std::string        name;
        MatchStats::Record stats;
    };
    std::vector<Entry> entries;
    for (auto* player : room.players({.team = team})) {
        entries.push_back({player, cleanName(*player), room.stats().get(nameOf(*player))});
    }
    bool lobby = room.phases().inLobby(); // the numbers there are those of the last match
    std::ranges::stable_sort(entries, [&](Entry const& a, Entry const& b) {
        if (!lobby && a.stats.kills != b.stats.kills) return a.stats.kills > b.stats.kills;
        return localeCompare(a.name, b.name) < 0;
    });
    for (auto const& [player, name, stats] : entries) {
        auto value = [&](int count) { return lobby ? std::string() : number(count); };
        out.push_back(gridRow(
            kind, idOf(*player) == idOf(viewer), sizeOf(name), value(stats.kills), value(stats.deaths), value(stats.assists),
            pingOf(*player), cat(teamColor(team), name)
        ));
    }
}

// "觀戰：A、B", nothing without players. The pack takes out "W§7" (gen_pause.py): a W alone would also be taken out of the names.
void addWatching(std::vector<std::string>& out, std::string const& label, std::vector<Player*> const& players) {
    std::string names;
    for (auto* player : players) names += cat(names.empty() ? "" : "、", cleanName(*player));
    if (!names.empty()) out.push_back(cat("W", FC::Gray, label, "：", FC::White, names));
}
} // namespace

std::vector<std::string> rows(Player& viewer) {
    Room& room  = Rooms::of(viewer);
    auto own   = MemberManager::getPlayerTeam(viewer);
    auto left  = own == TeamEnum::Defender ? TeamEnum::Defender : TeamEnum::Attacker; // who watches has the attackers there
    auto right = left == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
    bool lobby = room.phases().inLobby();

    std::vector<std::string> out;
    auto score = [&room](TeamEnum team) {
        auto name = team == TeamEnum::Attacker ? "attacker_score" : "defender_score";
        return cat(teamColor(team), std::to_string((int)room.variables().number(name, 0)));
    };
    out.push_back(cat("S", lobby ? L::translate("hud.pause.lobby") : cat(score(left), FC::White, " : ", score(right))));

    // Like W in addWatching(): the pack takes out "M§7", for an M alone may come again in the name of the map.
    auto info = cat("M", FC::Gray, MapRegister::getMap(room.gameMapId()).shortName, " · ", L::translate(cat("mode.", toString(room.gameMode()))));
    if (auto round = Sidebar::roundText(room); !round.empty()) info += cat(" · ", round);
    out.push_back(std::move(info));

    auto heading = [&](char kind, TeamEnum team) {
        auto name  = L::translate(cat("team.", toString(team)));
        auto title = [&](char const* letter) { return lobby ? "" : letter; };
        out.push_back(gridRow(kind, false, 'a', title("K"), title("D"), title("A"), {FC::Gray, "ms"}, cat(teamColor(team), name)));
    };
    heading('H', left);
    heading('I', right);
    addTeam(room, out, 'L', left, viewer);
    addTeam(room, out, 'R', right, viewer);

    std::vector<Player*> undecided, watching;
    for (auto* player : room.players({.team = TeamEnum::Spectator})) {
        (lobby && !MemberManager::chosenTeam(*player) ? undecided : watching).push_back(player);
    }
    addWatching(out, L::translate("team.auto"), undecided);
    addWatching(out, L::translate("team.Spectator"), watching);
    return out;
}

void update(Room& room) {
    auto now = scheduler().currentTick();
    if (now < gUpdateAt[room.id()]) return;
    gUpdateAt[room.id()] = now + UPDATE_INTERVAL;
    if (now >= gPingAt[room.id()]) {
        gPingAt[room.id()] = now + PING_INTERVAL;
        std::erase_if(gPings, [&room](auto const& entry) { return MemberManager::roomOf(entry.first) == room.id(); });
    }
    for (auto* player : room.players()) { // all of them, or who has just come
        if (!gPings.contains(idOf(*player))) gPings[idOf(*player)] = xbf::pingOf(*player);
    }

    for (auto* player : room.players()) {
        if (BotManager::isBot(*player)) continue;
        auto  texts = rows(*player);
        auto& shown = gShown[idOf(*player)];
        if (std::ranges::equal(texts, shown, {}, {}, &ListRow::text)) continue;
        std::vector<ListRow> next;
        for (auto& text : texts) {
            // The client never learns another text for an id.
            auto known = std::ranges::find(shown, text, &ListRow::text);
            next.push_back({known != shown.end() ? known->id : ++gNextRow, std::move(text)});
        }
        shown = std::move(next);
        setPlayerList(*player, shown);
    }
}

void forget(PlayerId id) { gShown.erase(id); }

void leave(Player& player) {
    if (gShown.erase(idOf(player))) setPlayerList(player, {});
}

void shutdown() {
    for (auto const& [id, shown] : gShown) {
        if (auto* player = findPlayer(id)) setPlayerList(*player, {});
    }
    gShown.clear();
    gPings.clear();
    gUpdateAt.clear();
    gPingAt.clear(); // gNextRow goes on: the clients may still know the old ones
}

} // namespace xbf::game::PauseTable
