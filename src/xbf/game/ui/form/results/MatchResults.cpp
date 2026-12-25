#include "xbf/game/ui/form/results/MatchResults.h"

#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace xbf::game::MatchResults {

namespace {

constexpr char const* TITLE_MARKER = "§s§h§o§p§e§r"; // must match tools/rp/gen_shop_form.py
constexpr int         MAX_ROWS     = 7;              // per team, what the page has room for
constexpr int         SHOW_DELAY   = 3 * 20;
constexpr int         RETRY_DELAY  = 20; // the client refuses a form while chat or another screen is open
constexpr int         MAX_RETRIES  = 15;

struct Row {
    std::string        name;
    MatchStats::Record stats;
};
struct Page {
    MatchFinishedEvent match;
    std::vector<Row>   attackers, defenders;
};
using Cell = std::function<std::string(Row const&)>;

std::vector<Row> rowsOf(TeamEnum team) {
    std::vector<Row> rows;
    for (auto* player : MemberManager::getPlayers({.team = team})) {
        auto name = nameOf(*player);
        rows.push_back({name, MatchStats::get(name)});
    }
    std::stable_sort(rows.begin(), rows.end(), [](Row const& a, Row const& b) {
        if (a.stats.kills != b.stats.kills) return a.stats.kills > b.stats.kills;
        if (a.stats.damage != b.stats.damage) return a.stats.damage > b.stats.damage;
        return a.stats.deaths < b.stats.deaths;
    });
    return rows;
}

std::string headshotRate(MatchStats::Record const& s) {
    return s.kills > 0 ? std::to_string(std::lround(100.0 * s.headshots / s.kills)) + "%" : "-";
}

void addTable(
    ll::form::SimpleForm& form,
    char                  team,
    std::string const&    heading,
    std::vector<Row>      rows,
    bool                  bombPlant,
    std::string const&    viewer
) {
    // too many players: keep the best ones, and the viewer
    if (rows.size() > (size_t)MAX_ROWS) {
        auto self = std::find_if(rows.begin() + MAX_ROWS, rows.end(), [&](Row const& r) { return r.name == viewer; });
        if (self != rows.end()) rows[MAX_ROWS - 1] = *self;
        rows.resize(MAX_ROWS);
    }

    auto column = [&](char kind, std::string const& title, Cell const& cell) {
        std::string text = std::string("xr") + team + kind + ":" + title;
        // the colour is repeated on every line; the viewer's own row is highlighted
        for (auto const& row : rows) {
            text += cat("\n", row.name == viewer ? FC::Yellow : FC::White, cell(row));
        }
        form.appendButton(text);
    };
    auto value = [&](char const* key, Cell const& cell) { column('V', cat(FC::Gray, L::translate(key)), cell); };

    column('N', heading, [](Row const& r) { return r.name; });
    value("results.kills", [](Row const& r) { return std::to_string(r.stats.kills); });
    value("results.deaths", [](Row const& r) { return std::to_string(r.stats.deaths); });
    value("results.assists", [](Row const& r) { return std::to_string(r.stats.assists); });
    value("results.damage", [](Row const& r) { return std::to_string(std::lround(r.stats.damage)); });
    value("results.headshot", [](Row const& r) { return headshotRate(r.stats); });
    if (bombPlant) {
        value("results.plants", [](Row const& r) { return std::to_string(r.stats.plants); });
        value("results.defuses", [](Row const& r) { return std::to_string(r.stats.defuses); });
    }
}

std::string outcomeFor(Player& viewer, MatchFinishedEvent const& match) {
    if (!match.winner) return cat(FC::Yellow, L::translate("results.draw"));
    auto team = MemberManager::getPlayerTeam(viewer);
    if (team == *match.winner) return cat(FC::Green, L::translate("results.win"));
    if (team == TeamEnum::Attacker || team == TeamEnum::Defender) return cat(FC::Red, L::translate("results.lose"));
    bool attackers = *match.winner == TeamEnum::Attacker;
    return cat(FC::White, L::translate(attackers ? "results.attacker_win" : "results.defender_win"));
}

// The page may arrive late (retries): not on top of the next match.
bool matchIsOver() { return PhaseManager::inLobby() || PhaseManager::getPhase().phaseId().ends_with(".gameover"); }

void send(PlayerId id, std::shared_ptr<Page const> const& page, std::string const& outcome, int retries) {
    auto* player = findPlayer(id);
    if (!player || !matchIsOver()) return;

    auto const& match   = page->match;
    auto        viewer  = nameOf(*player);
    auto        heading = [](char const* color, char const* key, int score) {
        return cat(color, L::translate(key), "  ", FC::White, std::to_string(score));
    };

    ll::form::SimpleForm form{TITLE_MARKER + L::translate("results.title"), outcome};
    auto attackers = heading(FC::Gold, "results.attacker", match.attackerScore);
    auto defenders = heading(FC::Aqua, "results.defender", match.defenderScore);
    addTable(form, 'A', attackers, page->attackers, match.bombPlant, viewer);
    addTable(form, 'D', defenders, page->defenders, match.bombPlant, viewer);
    form.sendTo(*player, [id, page, outcome, retries](Player&, int, ll::form::FormCancelReason reason) {
        if (reason != ModalFormCancelReason::UserBusy || retries <= 0) return;
        scheduler().runTimeout([=] { send(id, page, outcome, retries - 1); }, RETRY_DELAY);
    });
}

} // namespace

void show(MatchFinishedEvent const& match) {
    auto page = std::make_shared<Page const>(
        Page{.match = match, .attackers = rowsOf(TeamEnum::Attacker), .defenders = rowsOf(TeamEnum::Defender)}
    );
    for (auto* player : MemberManager::getPlayers()) {
        if (isSimulated(*player)) continue; // test bots
        scheduler().runTimeout(
            [id = idOf(*player), page, outcome = outcomeFor(*player, match)] { send(id, page, outcome, MAX_RETRIES); },
            SHOW_DELAY
        );
    }
}

} // namespace xbf::game::MatchResults
