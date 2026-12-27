#include "xbf/game/ui/form/results/ResultsTable.h"

#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace xbf::game::ResultsTable {

namespace {

std::string headshotRate(MatchStats::Record const& s) {
    return s.kills > 0 ? std::to_string(std::lround(100.0 * s.headshots / s.kills)) + "%" : "-";
}

} // namespace

void sortRows(std::vector<Row>& rows) {
    std::stable_sort(rows.begin(), rows.end(), [](Row const& a, Row const& b) {
        if (a.stats.kills != b.stats.kills) return a.stats.kills > b.stats.kills;
        if (a.stats.damage != b.stats.damage) return a.stats.damage > b.stats.damage;
        return a.stats.deaths < b.stats.deaths;
    });
}

std::vector<std::string> buttons(
    char                    team,
    std::string const&      heading,
    std::vector<Row> const& rows,
    bool                    bombPlant,
    std::string const&      viewer
) {
    std::vector<std::string> out;

    auto add = [&](char kind, std::string const& text) { out.push_back(std::string("xr") + team + kind + ":" + text); };
    auto lines = [&](char kind, std::function<std::string(Row const&)> const& cell) {
        if (rows.empty()) return;
        std::string text;
        for (auto const& row : rows) { // the colour is repeated on every line
            text += cat(text.empty() ? "" : "\n", row.name == viewer ? FC::Yellow : FC::White, cell(row));
        }
        add(kind, text);
    };
    auto value = [&](char const* key, std::function<std::string(MatchStats::Record const&)> const& cell) {
        add('T', cat(FC::Gray, L::translate(key)));
        lines('V', [&](Row const& row) { return cell(row.stats); });
    };
    using Stats = MatchStats::Record;

    add('H', heading);
    lines('N', [](Row const& row) { return row.name; });
    value("results.kills", [](Stats const& s) { return std::to_string(s.kills); });
    value("results.deaths", [](Stats const& s) { return std::to_string(s.deaths); });
    value("results.assists", [](Stats const& s) { return std::to_string(s.assists); });
    value("results.damage", [](Stats const& s) { return std::to_string(std::lround(s.damage)); });
    value("results.headshot", headshotRate);
    if (bombPlant) {
        value("results.plants", [](Stats const& s) { return std::to_string(s.plants); });
        value("results.defuses", [](Stats const& s) { return std::to_string(s.defuses); });
    }
    return out;
}

std::string ownResult(std::vector<Row> const& rows, std::string const& viewer) {
    for (std::size_t i = VISIBLE_ROWS; i < rows.size(); ++i) {
        auto const& [name, stats] = rows[i];
        if (name == viewer) return L::translate("results.own", i + 1, stats.kills, stats.deaths, stats.assists);
    }
    return {};
}

} // namespace xbf::game::ResultsTable
