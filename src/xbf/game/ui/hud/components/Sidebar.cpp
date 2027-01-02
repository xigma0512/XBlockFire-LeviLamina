#include "xbf/game/ui/hud/components/Sidebar.h"

#include "xbf/api/Scheduler.h"
#include "xbf/api/Sidebar.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/components/PingText.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include <algorithm>
#include <map>
#include <unordered_map>

namespace xbf::game::Sidebar {

namespace {
constexpr int UPDATE_INTERVAL = 4;  // ticks
constexpr int PING_INTERVAL   = 20; // ticks

struct Client {
    std::string          title;
    std::vector<ListRow> shown;
    std::optional<int>   ping;
};
std::unordered_map<PlayerId, Client> gClients;
std::map<RoomId, std::uint64_t>      gUpdateAt, gPingAt; // next time
std::int64_t                         gNextRow = 0;

// The scores already count the round that has just ended, unless a team has left: that ends the match without a point.
int roundNumber(Room& room) {
    auto phase    = room.phases().getPhase().phaseId();
    int  attacker = (int)room.variables().number("attacker_score", 0), defender = (int)room.variables().number("defender_score", 0);
    bool counted  = phase == BombPlantPhaseEnum::RoundEnd
                || (phase == BombPlantPhaseEnum::Gameover && MatchRules::winner(room.rules().bombPlant, attacker, defender));
    return attacker + defender + (counted ? 0 : 1);
}

// The pack takes the first 15 bytes for the name (scoreboards.json): the color and up to four Chinese characters, filled up with
// spaces. The value has its own color: the client takes a text of digits and spaces alone for a number and draws nothing.
std::string row(char const* key, std::string const& value) {
    auto name = L::translate(key);
    name.resize(12, ' ');
    return cat(FC::Gray, name, FC::White, value);
}

bool hasRounds(Room& room) { return !room.phases().inLobby() && room.gameMode() == GameModeEnum::BombPlant; }

std::string modeName(Room& room) { return L::translate(cat("mode.", toString(room.gameMode()))); }

std::string title(Room& room) {
    if (hasRounds(room)) return roundText(room);
    return cat(FC::White, room.phases().inLobby() ? L::translate("hud.pause.lobby") : modeName(room));
}

std::string pingText(Client const& client) {
    if (!client.ping) return cat(FC::Gray, "--");
    int ping = PingText::rounded(*client.ping);
    // The pack recognises this row, and draws the signal bars, by the value's color followed by the ping's (scoreboards.json):
    // no other row may have FC::White directly followed by green, yellow or red.
    return cat(PingText::color(ping), std::to_string(ping), " ms");
}

void show(Player& player, Client& client, std::string const& title, std::vector<std::string> const& texts) {
    if (title == client.title && std::ranges::equal(texts, client.shown, {}, {}, &ListRow::text)) return;
    std::vector<ListRow> next;
    for (std::size_t i = 0; i < texts.size(); ++i) {
        bool same = i < client.shown.size() && client.shown[i].text == texts[i];
        next.push_back({same ? client.shown[i].id : ++gNextRow, texts[i]}); // the client never learns another text for an id
    }
    setSidebar(player, title, title == client.title ? client.shown : std::vector<ListRow>{}, next);
    client.title = title;
    client.shown = std::move(next);
}
} // namespace

std::string roundText(Room& room) {
    if (!hasRounds(room)) return "";
    int  round    = roundNumber(room);
    int  overtime = MatchRules::overtimeRound(room.rules().bombPlant, round);
    auto text     = cat(FC::White, L::translate("hud.sidebar.round", overtime > 0 ? overtime : round));
    return overtime > 0 ? cat(text, " ", FC::LightPurple, L::translate("round.overtime")) : text;
}

void init() { removeSavedSidebar(); }

void update(Room& room) {
    auto now = scheduler().currentTick();
    if (now < gUpdateAt[room.id()]) return;
    gUpdateAt[room.id()] = now + UPDATE_INTERVAL;
    bool measured        = now >= gPingAt[room.id()];
    if (measured) gPingAt[room.id()] = now + PING_INTERVAL;

    // No clock and no score: both are in the match bar. The players are on the pause screen (PauseTable.h).
    bool const               smallLobby = room.id() == kLobbyRoom;
    auto                     heading    = smallLobby ? cat(FC::White, L::translate("hud.sidebar.lobby")) : title(room);
    std::vector<std::string> common;
    if (smallLobby) {
        common.push_back(row("hud.sidebar.online", std::to_string(allPlayers().size())));
        common.push_back(row("hud.sidebar.rooms", std::to_string(Rooms::all().size())));
    } else {
        common.push_back(row("hud.sidebar.map", MapRegister::getMap(room.gameMapId()).shortName));
        if (room.phases().inLobby() || hasRounds(room)) common.push_back(row("hud.sidebar.mode", modeName(room))); // or it is the heading
        if (!hasRounds(room)) common.push_back(row("hud.sidebar.players", std::to_string(room.players().size())));
    }
    for (auto* player : room.players()) {
        if (BotManager::isBot(*player)) continue;
        auto [entry, isNew] = gClients.try_emplace(idOf(*player));
        auto& client        = entry->second;
        if (measured || isNew) client.ping = pingOf(*player);

        auto texts = common;
        texts.push_back(row("hud.sidebar.ping", pingText(client)));
        for (auto& line : DebugInfo::format()) texts.push_back(std::move(line));
        // The heading begins with the color of the own team, of which the pack draws a line at the top (scoreboards.json).
        auto edge = room.phases().inLobby() ? FC::Gray : teamColor(MemberManager::getPlayerTeam(*player));
        show(*player, client, cat(edge, heading), texts);
    }
}

void clear(RoomId room) {
    for (auto& [id, client] : gClients) {
        if (MemberManager::roomOf(id) != room) continue;
        auto* player = findPlayer(id);
        if (player && !client.shown.empty()) setSidebar(*player, "", client.shown, {});
        client.shown.clear();
    }
    gUpdateAt.erase(room);
}

void forget(PlayerId id) { gClients.erase(id); }

void leave(Player& player) {
    auto it = gClients.find(idOf(player));
    if (it == gClients.end() || it->second.shown.empty()) return;
    setSidebar(player, "", it->second.shown, {});
    it->second.shown.clear();
}

void shutdown() {
    for (auto& [id, client] : gClients) {
        auto* player = findPlayer(id);
        if (player && !client.shown.empty()) setSidebar(*player, "", client.shown, {});
    }
    gClients.clear();
    gUpdateAt.clear();
    gPingAt.clear(); // gNextRow goes on: the clients may still know the old ones
}

} // namespace xbf::game::Sidebar
