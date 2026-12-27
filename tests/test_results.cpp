// The texts of the results page. The resource pack lays them out (tools/rp/gen_shop_form.py).

#include "GameTest.h"

#include "xbf/game/ui/form/results/ResultsTable.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace xbf::game;
using namespace check;

namespace {

using ResultsTable::Row;

std::vector<Row> team(int players) {
    std::vector<Row> rows;
    for (int i = 1; i <= players; ++i) {
        rows.push_back({"P" + std::to_string(i), {.kills = 100 - i, .deaths = i, .assists = 1, .headshots = 1}});
    }
    return rows;
}

std::vector<std::string> linesOf(std::string const& text) {
    std::vector<std::string> lines;
    for (size_t at = 0;;) {
        auto end = text.find('\n', at);
        lines.push_back(text.substr(at, end - at));
        if (end == std::string::npos) return lines;
        at = end + 1;
    }
}

// The texts of one kind, without the tag.
std::vector<std::string> ofKind(std::vector<std::string> const& buttons, std::string const& tag) {
    std::vector<std::string> texts;
    for (auto const& button : buttons) {
        if (button.starts_with(tag + ":")) texts.push_back(button.substr(tag.size() + 1));
    }
    return texts;
}

} // namespace

TEST("results: every player of a large team is listed, in every column") {
    for (int players : {1, 5, 7, 8, 14, 30}) {
        auto buttons = ResultsTable::buttons('A', "heading", team(players), true, "P1");
        auto names   = ofKind(buttons, "xrAN");
        auto values  = ofKind(buttons, "xrAV");
        CHECK_EQ(names.size(), (size_t)1);
        CHECK_EQ(values.size(), (size_t)7);
        CHECK_EQ(linesOf(names.at(0)).size(), (size_t)players);
        for (auto const& column : values) CHECK_EQ(linesOf(column).size(), (size_t)players);
        CHECK_EQ(linesOf(names.at(0)).back(), (players == 1 ? "§eP" : "§fP") + std::to_string(players));
    }
}

TEST("results: the headings are apart from the rows") {
    auto buttons = ResultsTable::buttons('D', "heading", team(3), false, "");
    CHECK(ofKind(buttons, "xrDH") == std::vector<std::string>{"heading"});
    auto titles = ofKind(buttons, "xrDT");
    CHECK_EQ(titles.size(), (size_t)5); // without plants and defuses
    CHECK_EQ(titles.at(0), std::string("§7擊殺"));
    CHECK_EQ(ofKind(buttons, "xrDV").size(), titles.size());
    CHECK_EQ(ofKind(buttons, "xrDV").at(0), std::string("§f99\n§f98\n§f97"));
    CHECK_EQ(buttons.size(), (size_t)12); // nothing else
}

TEST("results: the viewer's row is marked in every column, wherever it is") {
    auto buttons = ResultsTable::buttons('A', "heading", team(14), true, "P12");
    for (auto const& button : buttons) {
        if (!button.starts_with("xrAN") && !button.starts_with("xrAV")) continue;
        auto lines = linesOf(button.substr(5));
        for (size_t i = 0; i < lines.size(); ++i) CHECK_EQ(lines[i].substr(0, 3), std::string(i == 11 ? "§e" : "§f"));
    }
}

TEST("results: a team without players has headings and no rows") {
    auto buttons = ResultsTable::buttons('A', "heading", {}, false, "P1");
    CHECK_EQ(ofKind(buttons, "xrAH").size(), (size_t)1);
    CHECK_EQ(ofKind(buttons, "xrAT").size(), (size_t)5);
    CHECK(ofKind(buttons, "xrAN").empty());
    CHECK(ofKind(buttons, "xrAV").empty());
}

TEST("results: the best player comes first") {
    std::vector<Row> rows{
        {"few", {.kills = 1}},
        {"deaths", {.kills = 5, .deaths = 4, .damage = 10}},
        {"damage", {.kills = 5, .deaths = 9, .damage = 20}},
        {"best", {.kills = 5, .deaths = 3, .damage = 20}},
    };
    ResultsTable::sortRows(rows);
    std::string order;
    for (auto const& row : rows) order += row.name + " ";
    CHECK_EQ(order, std::string("best damage deaths few "));
}

TEST("results: players whose row is out of sight read their result in the title") {
    auto rows = team(14);
    CHECK_EQ(ResultsTable::ownResult(rows, "P5"), std::string());
    CHECK_EQ(ResultsTable::ownResult(rows, "P6"), std::string("你：第 6 名，94/6/1"));
    CHECK_EQ(ResultsTable::ownResult(rows, "P14"), std::string("你：第 14 名，86/14/1"));
    CHECK_EQ(ResultsTable::ownResult(rows, "spectator"), std::string());
}
