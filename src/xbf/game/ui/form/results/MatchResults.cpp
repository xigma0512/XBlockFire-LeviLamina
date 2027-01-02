#include "xbf/game/ui/form/results/MatchResults.h"

#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/results/ResultsTable.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

#include <memory>
#include <string>
#include <vector>

namespace xbf::game::MatchResults {

namespace {

constexpr char const* TITLE_MARKER = "§s§h§o§p§e§r"; // must match tools/rp/gen_shop_form.py
constexpr int         SHOW_DELAY   = 3 * 20;
constexpr int         RETRY_DELAY  = 20; // the client refuses a form while chat or another screen is open
constexpr int         MAX_RETRIES  = 15;

using ResultsTable::Row;

struct Page {
    MatchFinishedEvent match;
    std::vector<Row>   attackers, defenders;
};

std::vector<Row> rowsOf(Room& room, TeamEnum team) {
    std::vector<Row> rows;
    for (auto* player : room.players({.team = team})) {
        auto name = nameOf(*player);
        rows.push_back({name, room.stats().get(name)});
    }
    ResultsTable::sortRows(rows);
    return rows;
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
bool matchIsOver(Room& room) { return room.phases().inLobby() || room.phases().getPhase().phaseId().ends_with(".gameover"); }

void send(PlayerId id, std::shared_ptr<Page const> const& page, std::string const& outcome, int retries) {
    auto* player = findPlayer(id);
    if (!player || !matchIsOver(Rooms::get(page->match.room))) return;

    auto const& match   = page->match;
    auto        viewer  = nameOf(*player);
    auto        heading = [](char const* color, char const* key, int score) {
        return cat(color, L::translate(key), "  ", FC::White, std::to_string(score));
    };

    auto title = TITLE_MARKER + L::translate("results.title");
    for (auto const* rows : {&page->attackers, &page->defenders}) {
        if (auto own = ResultsTable::ownResult(*rows, viewer); !own.empty()) title += cat("  ", FC::Yellow, own);
    }
    ll::form::SimpleForm form{title, outcome};

    auto addTable = [&](char team, std::string const& text, std::vector<Row> const& rows) {
        for (auto const& button : ResultsTable::buttons(team, text, rows, match.bombPlant, viewer)) form.appendButton(button);
    };
    addTable('A', heading(FC::Gold, "results.attacker", match.attackerScore), page->attackers);
    addTable('D', heading(FC::Aqua, "results.defender", match.defenderScore), page->defenders);
    form.sendTo(*player, [id, page, outcome, retries](Player&, int, ll::form::FormCancelReason reason) {
        if (reason != ModalFormCancelReason::UserBusy || retries <= 0) return;
        scheduler().runTimeout([=] { send(id, page, outcome, retries - 1); }, RETRY_DELAY);
    });
}

} // namespace

void show(MatchFinishedEvent const& match) {
    Room& room = Rooms::get(match.room);
    auto  page = std::make_shared<Page const>(
        Page{.match = match, .attackers = rowsOf(room, TeamEnum::Attacker), .defenders = rowsOf(room, TeamEnum::Defender)}
    );
    for (auto* player : room.players()) {
        if (isSimulated(*player)) continue; // test bots
        scheduler().runTimeout(
            [id = idOf(*player), page, outcome = outcomeFor(*player, match)] { send(id, page, outcome, MAX_RETRIES); },
            SHOW_DELAY
        );
    }
}

} // namespace xbf::game::MatchResults
