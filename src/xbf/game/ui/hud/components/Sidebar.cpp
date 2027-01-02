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
std::uint64_t                        gUpdateAt = 0, gPingAt = 0;
std::int64_t                         gNextRow = 0;

// The scores already count the round that has just ended, unless a team has left: that ends the match without a point.
int roundNumber() {
    auto phase    = gameroom().phases().getPhase().phaseId();
    int  attacker = (int)gameroom().variables().number("attacker_score", 0), defender = (int)gameroom().variables().number("defender_score", 0);
    bool counted  = phase == BombPlantPhaseEnum::RoundEnd
                || (phase == BombPlantPhaseEnum::Gameover && MatchRules::winner(gameroom().rules().bombPlant, attacker, defender));
    return attacker + defender + (counted ? 0 : 1);
}

// The pack takes the first 15 bytes for the name (scoreboards.json): the color and up to four Chinese characters, filled up with
// spaces. The value has its own color: the client takes a text of digits and spaces alone for a number and draws nothing.
std::string row(char const* key, std::string const& value) {
    auto name = L::translate(key);
    name.resize(12, ' ');
    return cat(FC::Gray, name, FC::White, value);
}

bool hasRounds() { return !gameroom().phases().inLobby() && gameroom().gameMode() == GameModeEnum::BombPlant; }

std::string modeName() { return L::translate(cat("mode.", toString(gameroom().gameMode()))); }

std::string title() {
    if (hasRounds()) return roundText();
    return cat(FC::White, gameroom().phases().inLobby() ? L::translate("hud.pause.lobby") : modeName());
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

std::string roundText() {
    if (!hasRounds()) return "";
    int  round    = roundNumber();
    int  overtime = MatchRules::overtimeRound(gameroom().rules().bombPlant, round);
    auto text     = cat(FC::White, L::translate("hud.sidebar.round", overtime > 0 ? overtime : round));
    return overtime > 0 ? cat(text, " ", FC::LightPurple, L::translate("round.overtime")) : text;
}

void init() { removeSavedSidebar(); }

void update() {
    auto now = scheduler().currentTick();
    if (now < gUpdateAt) return;
    gUpdateAt     = now + UPDATE_INTERVAL;
    bool measured = now >= gPingAt;
    if (measured) gPingAt = now + PING_INTERVAL;

    // No clock and no score: both are in the match bar. The players are on the pause screen (PauseTable.h).
    auto                     heading = title();
    std::vector<std::string> common{row("hud.sidebar.map", MapRegister::getMap(gameroom().gameMapId()).shortName)};
    if (gameroom().phases().inLobby() || hasRounds()) common.push_back(row("hud.sidebar.mode", modeName())); // or it is the heading
    if (!hasRounds()) common.push_back(row("hud.sidebar.players", std::to_string(gameroom().players().size())));
    for (auto* player : gameroom().players()) {
        if (BotManager::isBot(*player)) continue;
        auto [entry, isNew] = gClients.try_emplace(idOf(*player));
        auto& client        = entry->second;
        if (measured || isNew) client.ping = pingOf(*player);

        auto texts = common;
        texts.push_back(row("hud.sidebar.ping", pingText(client)));
        for (auto& line : DebugInfo::format()) texts.push_back(std::move(line));
        // The heading begins with the color of the own team, of which the pack draws a line at the top (scoreboards.json).
        auto edge = gameroom().phases().inLobby() ? FC::Gray : teamColor(MemberManager::getPlayerTeam(*player));
        show(*player, client, cat(edge, heading), texts);
    }
}

void clear() {
    for (auto& [id, client] : gClients) {
        auto* player = findPlayer(id);
        if (player && !client.shown.empty()) setSidebar(*player, "", client.shown, {});
        client.shown.clear();
    }
    gUpdateAt = 0;
}

void forget(PlayerId id) { gClients.erase(id); }

void shutdown() {
    clear();
    gClients.clear();
    gPingAt = 0; // gNextRow goes on: the clients may still know the old ones
}

} // namespace xbf::game::Sidebar
