// What the players see during a match: the bar at the top with its notifications, and the kill messages.

#include "GameTest.h"

#include "xbf/api/Events.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/hud/components/KillFeed.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

// ---- the bar ----

// What can be in a notification. The resource pack takes the letters G..S out of it (TopBar.h).
char const* const NOTICES[] = {
    "round.buying", "round.start", "round.end.win", "round.end.loss", "results.attacker_win", "results.defender_win",
    "c4.planted.title", "game.switch_side.title", "round.overtime", "match.loading",
    "game.over.win", "game.over.loss", "game.over.spectator",
};

bool hasPayloadLetters(std::string_view text) {
    return std::ranges::any_of(text, [](char c) { return c >= 'G' && c <= 'S'; });
}

struct Bar {
    std::string              error; // empty: the resource pack can read it
    int                      own = 0, enemy = 0;
    std::string              time, ownPips, enemyPips; // pips: + alive, - dead
    bool                     red = false, attacker = false, planted = false, survival = false;
    int                      map = 0;
    std::vector<std::string> notices; // without colors
};

// Reads the title like ui/hud_screen.json (tools/rp/gen_rp.py): every value at its place, the rest is the notification.
Bar readBar(std::string const& title) {
    constexpr size_t MARKER = 7, VALUES = 33, MINIMAP = 1 + Minimap::MARKERS * (1 + 2 * Minimap::CELL_BITS);

    Bar bar;
    if (!title.starts_with("xbfhud:") || title.size() < MARKER + VALUES + MINIMAP) return bar.error = "no bar: " + title, bar;
    size_t at   = MARKER;
    auto   next = [&](std::string const& allowed) { // in the order G..S
        size_t value = title[at] >= 'G' && title[at] <= 'S' ? (size_t)(title[at] - 'G') : 99;
        if (value >= 13 || !allowed.contains("0123456789 :."[value])) {
            if (bar.error.empty()) bar.error = "letter " + std::to_string(at - MARKER) + " of " + title;
            value = 0;
        }
        ++at;
        return "0123456789 :."[value];
    };
    std::string const digits = "0123456789";
    auto score = [&] {
        char tens = next(digits + " "), units = next(digits);
        return (tens == ' ' ? 0 : 10 * (tens - '0')) + (units - '0');
    };
    auto pips = [&] {
        std::string row;
        for (int i = 0; i < 10; ++i) row += next("012");
        std::string shown;
        for (char c : row.substr(0, row.find('0'))) shown += c == '1' ? '+' : '-';
        return shown;
    };
    bar.own   = score();
    bar.enemy = score();
    for (int i = 0; i < 5; ++i) bar.time += next(i == 2 ? ":." : digits);
    bar.red       = next("01") == '1';
    bar.ownPips   = pips();
    bar.enemyPips = pips();
    bar.attacker  = next("01") == '0';
    bar.planted   = next("01") == '1';
    bar.survival  = next("01") == '0';
    bar.map       = next(digits) - '0';
    for (int marker = 0; marker < Minimap::MARKERS; ++marker) {
        next(digits + " :.");
        for (int bit = 0; bit < 2 * Minimap::CELL_BITS; ++bit) next("01");
    }

    std::string notice = title.substr(at);
    if (hasPayloadLetters(notice)) bar.error = "the notification loses letters: " + notice;
    for (size_t color; (color = notice.find("§")) != std::string::npos;) notice.erase(color, std::string("§").size() + 1);
    std::istringstream lines(notice);
    for (std::string line; std::getline(lines, line);) bar.notices.push_back(line);
    return bar;
}

// Reads the bars of all players in every tick of a match, also while the phase changes: the first thing that is wrong.
struct EveryTick {
    std::string           wrong;
    int                   bars = 0;
    std::set<std::string> notices;

    EveryTick() {
        mTick = events::tick().subscribe([this] {
            for (auto* player : fake::ofType("minecraft:player")) look(*player);
        });
    }
    ~EveryTick() { events::tick().unsubscribe(mTick); }

private:
    SubscriptionId     mTick;
    std::set<PlayerId> mHasBar;

    void look(fake::Actor& player) {
        if (!PhaseManager::matchRunning()) {
            mHasBar.clear();
            return;
        }
        if (!mHasBar.contains(player.id) && !player.title.starts_with("xbfhud:")) return; // the match has just begun
        mHasBar.insert(player.id);
        ++bars;
        auto bar     = readBar(player.title);
        bool precise = bar.time.contains('.');
        if (bar.error.empty() && bar.red != (precise || bar.planted)) bar.error = "color of the time " + bar.time;
        if (bar.error.empty() && precise && bar.time >= "15") bar.error = "tenths at " + bar.time;
        if (bar.error.empty() && bar.map != gameroom().gameMapId()) bar.error = "map " + std::to_string(bar.map);
        if (bar.error.empty() && player.sidebar.empty()) bar.error = "no sidebar";
        if (!bar.error.empty() && wrong.empty()) wrong = phase() + ", " + player.name + ": " + bar.error;
        notices.insert(bar.notices.begin(), bar.notices.end());
    }
};

Bar  barOf(fake::Actor const& player) { return readBar(player.title); }
bool reads(fake::Actor const& player, std::string const& notice) { return std::ranges::contains(barOf(player).notices, notice); }

std::string listed(std::set<std::string> const& notices) {
    std::string text;
    for (auto const& notice : notices) text += "[" + notice + "]";
    return text;
}

std::string noticesOf(fake::Actor const& player) {
    auto bar = barOf(player);
    return listed({bar.notices.begin(), bar.notices.end()});
}

// "own:enemy" as this player sees it
std::string scoreFor(fake::Actor const& player) {
    auto bar = barOf(player);
    return std::to_string(bar.own) + ":" + std::to_string(bar.enemy);
}

fake::Actor& spectator(std::string const& name) {
    auto& player = fake::join(name);
    MemberManager::chooseTeam(player, TeamEnum::Spectator);
    return player;
}

void plant(fake::Actor& planter) {
    fake::world().blocks[{(int)std::floor(planter.pos.x), 80, (int)std::floor(planter.pos.z)}] = "minecraft:redstone_block";
    fake::select(planter, 3);
    fake::ticks(1 * SECOND);
    fake::use(planter);
    CHECK(runUntil("bombplant.c4planted", 10 * SECOND));
    fake::release(planter);
}

// ---- the kill messages ----

struct Feed {
    struct Line {
        std::string text;
        int         fade = -1; // 0 solid ... 9 nearly gone; -1: the resource pack does not draw it
        bool        own  = false;
    };
    std::vector<Line> lines;
    int               rows = 0; // that the resource pack draws
};

// Like FEED_ROWS in tools/rp/gen_rp.py: a row is there when its marker is in the text.
Feed feedOf(fake::Actor const& player) {
    Feed        feed;
    std::string text = player.bossBar;
    auto        take = [&](std::string const& marker) {
        size_t at = text.find(marker);
        if (at == std::string::npos) return false;
        text.erase(at, marker.size());
        return true;
    };
    std::map<int, Feed::Line> rows;
    for (int row = 0; row <= 9; ++row) {
        auto index = "§" + std::to_string(row);
        for (int level = 0; level <= 9; ++level)
            if (take("§1" + index + "§" + std::to_string(level) + "§r")) ++feed.rows, rows[row].fade = level;
        rows[row].own = take("§a" + index + "§r");
    }
    std::string const gap = "\n\n§r";
    for (int row = 0; !text.empty(); ++row) {
        size_t end     = text.find(gap);
        rows[row].text = text.substr(0, end);
        feed.lines.push_back(rows[row]);
        text = end == std::string::npos ? "" : text.substr(end + gap.size());
    }
    return feed;
}

Feed::Line newest(fake::Actor const& player) {
    auto feed = feedOf(player);
    return feed.lines.empty() ? Feed::Line{} : feed.lines.back();
}

} // namespace

// The two cells of a marker (Minimap.h): after the map letter, per marker the kind and six bits for each axis.
std::pair<int, int> cellsOf(fake::Actor const& player, int marker) {
    size_t at = 7 + 33 + 1 + marker * (1 + 2 * Minimap::CELL_BITS) + 1;
    if (player.title.size() < at + 2 * Minimap::CELL_BITS) return {-1, -1};
    auto cell = [&] {
        int value = 0;
        for (int bit = 0; bit < Minimap::CELL_BITS; ++bit) value = 2 * value + (player.title[at++] == 'H' ? 1 : 0);
        return value;
    };
    int x = cell();
    return {x, cell()};
}

TEST("minimap: the cells of the viewer and a teammate, x from the west and z from the north") {
    Game game;
    GameRoomFactory::createRoom(GameModeEnum::BombPlant, 5); // Cache: the two corners of its square differ a lot
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = {4050.5f, 80, 20.5f};
    bob.pos = {4130.5f, 80, -40.5f};
    fake::ticks(2 * TopBar::REFRESH);
    // the square of Cache begins at (4026, -81.5) and is 139 blocks long, in 64 cells
    CHECK((cellsOf(ann, 0) == std::pair{11, 46}));  // 24.5 and 102 blocks into it
    CHECK((cellsOf(ann, 1) == std::pair{48, 18}));  // 104.5 and 41
}

TEST("top bar: no notification has a letter that the resource pack takes out") {
    for (std::string key : NOTICES) {
        auto text = L::translate(key, 1, 20);
        CHECK(text != key);
        if (hasPayloadLetters(text)) fail(__FILE__, __LINE__, key + ": " + text);
    }
}

TEST("top bar: a whole match of bomb plant") {
    Game      game;
    EveryTick watch;
    // Names of letters that must not get into the title.
    auto& king = game.attacker("KING_ROMP");
    auto& lion = game.defender("LION_HQS");
    auto& moss = spectator("MOSS");
    lion.mapLoaded = false;
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    fake::ticks(5 * SECOND);
    CHECK(reads(king, "等待玩家載入地圖 2/3"));
    CHECK_EQ(barOf(king).time, "00:20"); // does not run yet
    lion.mapLoaded = true;
    fake::ticks(5);
    CHECK(reads(king, "購買階段"));
    CHECK(!reads(king, "等待玩家載入地圖 2/3"));
    fake::ticks(19 * SECOND);
    CHECK(reads(king, "購買階段")); // all the time

    // 1: shot
    CHECK(runUntil("bombplant.action", 5 * SECOND));
    fake::ticks(5);
    CHECK(reads(king, "回合開始"));
    CHECK(!reads(king, "購買階段"));
    CHECK_EQ(barOf(king).time, "01:59");
    CHECK(barOf(king).attacker);
    CHECK(!barOf(lion).attacker);
    CHECK(barOf(king).survival);
    CHECK_EQ(barOf(king).enemyPips, "+");
    shootDown(king, lion);
    CHECK(runUntil("bombplant.roundend", 20));
    fake::ticks(5);
    CHECK_EQ(barOf(king).ownPips, "+");
    CHECK_EQ(barOf(king).enemyPips, "-");
    CHECK_EQ(barOf(lion).ownPips, "-");
    CHECK_EQ(scoreFor(king), "1:0");
    CHECK_EQ(scoreFor(lion), "0:1");
    CHECK(reads(king, "回合勝利"));
    CHECK(reads(lion, "回合失敗"));
    CHECK(reads(moss, "進攻方獲勝"));

    // 2: the C4 explodes
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(4 * SECOND);
    CHECK(barOf(king).notices.empty());
    CHECK(!barOf(king).planted);
    plant(king);
    fake::ticks(5);
    CHECK(barOf(lion).planted);
    CHECK(barOf(lion).red);
    CHECK(reads(lion, "C4已被安裝"));
    CHECK(runUntil("bombplant.roundend", 55 * SECOND));
    CHECK_EQ(score("attacker"), 2);

    // 3: defused
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(king);
    lion.pos = king.pos;
    fake::select(lion, 3);
    fake::ticks(1 * SECOND);
    fake::use(lion);
    CHECK(runUntil("bombplant.roundend", 10 * SECOND));
    fake::release(lion);
    fake::ticks(5);
    CHECK(reads(lion, "回合勝利"));
    CHECK(reads(moss, "防守方獲勝"));
    CHECK(!barOf(king).planted);

    // 4: over by time
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(104 * SECOND);
    CHECK(!barOf(king).red);
    fake::ticks(2 * SECOND);
    CHECK(barOf(king).red);
    CHECK(runUntil("bombplant.roundend", 15 * SECOND));
    fake::ticks(5);
    CHECK_EQ(scoreFor(king), "2:2");

    // the sides change, the own team stays on the left
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    fake::ticks(5 * SECOND);
    CHECK(reads(king, "攻守互換"));
    CHECK(reads(king, "購買階段"));
    CHECK(!barOf(king).attacker);
    CHECK(barOf(lion).attacker);
    for (int round = 5; round <= 7; ++round) {
        if (round == 5) {
            CHECK(runUntil("bombplant.buying", 10 * SECOND));
            fake::ticks(5);
            CHECK(reads(king, "攻守互換"));
        }
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(5);
        CHECK(!reads(king, "攻守互換"));
        shootDown(king, lion);
        CHECK(runUntil(round < 7 ? "bombplant.roundend" : "bombplant.gameover", 20));
        fake::ticks(5);
        CHECK_EQ(scoreFor(king), std::to_string(round - 2) + ":2");
        CHECK_EQ(scoreFor(lion), "2:" + std::to_string(round - 2));
    }
    fake::ticks(9 * SECOND);
    CHECK(reads(king, "遊戲勝利"));
    CHECK(reads(lion, "遊戲失敗"));
    CHECK(reads(moss, "遊戲結束"));
    CHECK(runUntil("bombplant.idle", 5 * SECOND));
    for (auto* player : {&king, &lion, &moss}) CHECK_EQ(player->title, " ");

    CHECK_EQ(watch.wrong, "");
    CHECK(watch.bars > 3 * 200 * SECOND);
    // Whatever else is shown has to go into NOTICES. The overtime has its own test.
    std::set<std::string> known;
    for (std::string key : NOTICES)
        if (key != "round.overtime") known.insert(L::translate(key, 2, 3));
    CHECK_EQ(listed(watch.notices), listed(known));
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("top bar: a whole deathmatch, up to the sudden death") {
    Game game;
    fake::world().ground = 73; // of map 2
    GameRoomFactory::createRoom(GameModeEnum::Deathmatch, 2);
    fake::ticks(10);
    EveryTick watch;
    auto&     king = game.attacker("KING_ROMP");
    auto&     lion = game.defender("LION_HQS");
    auto&     moss = spectator("MOSS");
    lion.mapLoaded = false;
    game.start();
    CHECK(runUntil("deathmatch.pre_start", 20));
    fake::ticks(1 * SECOND);
    CHECK(reads(moss, "等待玩家載入地圖 2/3"));
    lion.mapLoaded = true;
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    fake::ticks(5);
    CHECK_EQ(barOf(king).time, "09:59");
    CHECK(!barOf(king).survival);
    CHECK_EQ(barOf(king).ownPips + barOf(king).enemyPips, "");

    shootDown(king, lion);
    fake::ticks(11 * SECOND); // respawned, and no longer invincible
    CHECK_EQ(scoreFor(king), "1:0");
    CHECK_EQ(scoreFor(lion), "0:1");
    shootDown(lion, king);
    fake::ticks(10 * 60 * SECOND);
    CHECK_EQ(phase(), "deathmatch.action");
    CHECK_EQ(barOf(king).time, "00.00");
    CHECK(barOf(king).red);
    shootDown(king, lion);
    CHECK(runUntil("deathmatch.gameover", 20));
    fake::ticks(9 * SECOND);
    CHECK_EQ(scoreFor(king), "2:1");
    CHECK(reads(king, "遊戲勝利"));
    CHECK(reads(lion, "遊戲失敗"));
    CHECK(reads(moss, "遊戲結束"));
    CHECK(runUntil("deathmatch.idle", 5 * SECOND));
    CHECK_EQ(king.title, " ");

    CHECK_EQ(watch.wrong, "");
    CHECK(watch.bars > 3 * 600 * SECOND);
    CHECK_EQ(listed(watch.notices), listed({"等待玩家載入地圖 2/3", "遊戲勝利", "遊戲失敗", "遊戲結束"}));
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("top bar: the tenth point of the overtime") {
    Game      game;
    EveryTick watch;
    auto&     king = game.attacker("KING_ROMP");
    game.defender("LION_HQS");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    setVariable("attacker_score", 9);
    setVariable("defender_score", 9);
    CHECK(runUntil("bombplant.gameover", 130 * SECOND));
    fake::ticks(5);
    CHECK_EQ(scoreFor(king), "9:10"); // the time was up
    CHECK(reads(king, "遊戲失敗"));
    CHECK_EQ(watch.wrong, "");
}

TEST("top bar: the overtime, and a match that is started over") {
    Game      game;
    EveryTick watch;
    auto&     king = game.attacker("KING_ROMP");
    game.defender("LION_HQS");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    setVariable("attacker_score", 4);
    setVariable("defender_score", 3);
    CHECK(runUntil("bombplant.roundend", 125 * SECOND));
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    fake::ticks(5);
    CHECK_EQ(scoreFor(king), "4:4");
    CHECK_EQ(noticesOf(king), listed({"攻守互換", "加時賽 · 購買階段"}));
    fake::ticks(6 * SECOND);
    CHECK_EQ(noticesOf(king), listed({"加時賽 · 購買階段"}));
    CHECK(runUntil("bombplant.action", 20 * SECOND));
    fake::ticks(5);
    CHECK_EQ(noticesOf(king), listed({"回合開始"}));
    CHECK(runUntil("bombplant.buying", 140 * SECOND)); // and in every other round of it
    fake::ticks(PhaseManager::getPhase().currentTick() - 1);
    CHECK_EQ(phase(), "bombplant.buying");
    CHECK(reads(king, "加時賽 · 購買階段")); // to the end of the phase

    game.stop(true);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5);
    CHECK_EQ(scoreFor(king), "0:0");
    CHECK(reads(king, "回合開始"));
    CHECK_EQ(barOf(king).notices.size(), 1u); // nothing of the old match
    CHECK_EQ(watch.wrong, "");
}

TEST("top bar: big teams and high scores keep every value at its place") {
    for (auto mode : {GameModeEnum::BombPlant, GameModeEnum::Deathmatch}) {
        bool const pips = mode == GameModeEnum::BombPlant;
        Game       game;
        game.setMode(mode);
        EveryTick                 watch;
        std::vector<fake::Actor*> attackers;
        for (int i = 1; i <= 12; ++i) attackers.push_back(&game.attacker("GOLEM" + std::to_string(i)));
        auto& lion = game.defender("LION_HQS");
        for (int i = 1; i <= 6; ++i) game.defender("PRISM" + std::to_string(i));
        game.start();
        CHECK(runUntil(pips ? "bombplant.action" : "deathmatch.action", 30 * SECOND));
        fake::ticks(5);
        CHECK_EQ(barOf(lion).ownPips, pips ? "+++++++" : "");
        CHECK_EQ(barOf(lion).enemyPips, pips ? "++++++++++" : ""); // no more than ten

        for (int i = 0; i < 11; ++i) fake::hurt(*attackers[i], &lion.player(), 100);
        fake::ticks(10);
        CHECK_EQ(barOf(lion).enemyPips, pips ? "+---------" : "");
        CHECK_EQ(barOf(*attackers[11]).ownPips, pips ? "+---------" : "");
        if (!pips) CHECK_EQ(scoreFor(lion), "11:0");
        CHECK_EQ(watch.wrong, "");
    }
}

TEST("deathmatch: the respawn countdown is on the screen all the time") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    shootDown(ann, cid);
    fake::ticks(5);
    int missing = 0, seconds = 0;
    for (std::string before; !MemberManager::isFighting(cid) && seconds < 9; fake::ticks()) {
        auto at = cid.subtitle.find(" 秒後重生");
        if (at == std::string::npos) ++missing;
        else if (auto now = cid.subtitle.substr(at - 1, 1); before != now) ++seconds, before = now;
        if (cid.actionBar.contains("重生")) ++missing; // the place of the ammunition
    }
    CHECK_EQ(missing, 0);
    CHECK_EQ(seconds, 5);
    fake::ticks(3);
    CHECK(!cid.subtitle.contains("重生"));
}

std::string withoutColors(std::string text) {
    for (size_t color; (color = text.find("§")) != std::string::npos;) text.erase(color, std::string("§").size() + 1);
    return text;
}
// The heading and the rows as "name: value", cut like in scoreboards.json: the first 15 bytes are the name.
std::vector<std::string> sidebarOf(fake::Actor const& player) {
    std::vector<std::string> lines{withoutColors(player.sidebarTitle)};
    CHECK_EQ(player.sidebarError, "");
    for (auto const& line : player.sidebar) {
        CHECK(line.size() > 15 && line.starts_with("§7"));
        CHECK(line.substr(15).starts_with("§"));
        auto name = withoutColors(line.substr(0, 15));
        lines.push_back(name.erase(name.find_last_not_of(' ') + 1) + ": " + withoutColors(line.substr(15)));
    }
    return lines;
}
std::string roundLine(fake::Actor const& player) { return sidebarOf(player).front(); }

TEST("sidebar: map, mode, round and ping, however many players there are") {
    Game  game;
    using Lines = std::vector<std::string>;
    auto& ann   = game.attacker("Ann");
    fake::ticks(5);
    CHECK_EQ(phase(), "bombplant.idle");
    CHECK(sidebarOf(ann) == Lines({"等待比賽開始", "地圖: Melon Map", "模式: 爆破模式", "人數: 1", "延遲: 30 ms"}));

    for (int i = 2; i <= 5; ++i) game.attacker("Attacker" + std::to_string(i));
    for (int i = 1; i <= 5; ++i) game.defender("Defender" + std::to_string(i));
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5);
    CHECK(sidebarOf(ann) == Lines({"第 1 回合", "地圖: Melon Map", "模式: 爆破模式", "延遲: 30 ms"}));
    CHECK(runUntil("bombplant.roundend", 300 * SECOND));
    fake::ticks(5);
    CHECK_EQ(roundLine(ann), "第 1 回合"); // the score has changed, the round has not
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    fake::ticks(5);
    CHECK_EQ(roundLine(ann), "第 2 回合");

    game.stop(false);
    fake::ticks(10);
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 30 * SECOND));
    fake::ticks(5);
    CHECK(sidebarOf(ann) == Lines({"團隊死鬥", "地圖: Melon Map", "人數: 10", "延遲: 30 ms"}));
}

TEST("sidebar: everybody sees the own ping") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    fake::ticks(5);
    cid.ping = 162;
    fake::ticks(2 * SECOND);
    CHECK_EQ(sidebarOf(ann).back(), "延遲: 30 ms");
    CHECK_EQ(sidebarOf(cid).back(), "延遲: 160 ms");
    // the pack knows the row, and how many bars it draws, by these codes (scoreboards.json)
    auto marked = [](std::string const& line) {
        return line.find("§f§a") != std::string::npos || line.find("§f§e") != std::string::npos
            || line.find("§f§c") != std::string::npos;
    };
    CHECK(ann.sidebar.back().ends_with("§f§a30 ms"));
    CHECK(cid.sidebar.back().ends_with("§f§c160 ms"));
    CHECK(std::none_of(ann.sidebar.begin(), ann.sidebar.end() - 1, marked)); // no other row
    for (auto [ping, color] : {std::pair{75, "§a"}, {80, "§e"}, {145, "§e"}, {150, "§c"}}) {
        cid.ping = ping;
        fake::ticks(2 * SECOND);
        CHECK(cid.sidebar.back().ends_with(std::string("§f") + color + std::to_string(ping) + " ms"));
    }

    // nothing is sent while nothing changes
    int sent = ann.sidebarsSent;
    ann.ping = 31;
    fake::ticks(5 * SECOND);
    CHECK_EQ(ann.sidebarsSent, sent);
    ann.ping = std::nullopt;
    fake::ticks(2 * SECOND);
    CHECK_EQ(sidebarOf(ann).back(), "延遲: --");
    CHECK(std::none_of(ann.sidebar.begin(), ann.sidebar.end(), marked)); // no bars without a ping
}

TEST("sidebar: the heading begins with the color of the own team, for the line at the top of the panel") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    fake::ticks(5);
    for (auto* player : {&ann, &cid}) CHECK_EQ(player->sidebarTitle, "§7§f等待比賽開始"); // grey in the lobby
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5);
    CHECK_EQ(ann.sidebarTitle, "§6§f第 1 回合");
    CHECK_EQ(cid.sidebarTitle, "§b§f第 1 回合");
    game.stop(false);
    fake::ticks(10);
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 30 * SECOND));
    fake::ticks(5);
    CHECK_EQ(ann.sidebarTitle, "§6§f團隊死鬥");
    CHECK_EQ(cid.sidebarTitle, "§b§f團隊死鬥");
}

TEST("sidebar: the short names of the maps, which fit") {
    Game  game;
    auto& ann = game.attacker("Ann");
    for (auto const& [id, map] : MapRegister::availableMaps()) {
        CHECK(!map.shortName.empty() && map.shortName.size() <= 9);
        GameRoomFactory::createRoom(GameModeEnum::BombPlant, id);
        fake::ticks(5);
        CHECK_EQ(sidebarOf(ann)[1], "地圖: " + map.shortName);
    }
}

struct Overtime {
    int  winningScore;
    bool overtime;
    int  regular; // rounds before the overtime
};

TEST("sidebar: the rounds of the overtime count from 1, and it begins after the round that leads to it") {
    // The time always runs out, so the defenders win every round.
    std::string const before_ = "第 ", end = " 回合", overtimeEnd = " 回合 加時賽";
    for (auto [winningScore, overtime, regular] :
         {Overtime{5, true, 8}, Overtime{2, true, 2}, Overtime{3, true, 4}, Overtime{2, false, 99}}) {
        Game  game;
        auto& ann = game.attacker("Ann");
        game.defender("Cid");
        auto config                   = MatchSettings::get();
        config.bombPlant.winningScore = winningScore;
        config.bombPlant.overtime     = overtime;
        CHECK(MatchSettings::set(config).corrections.empty());
        game.start();
        CHECK(runUntil("bombplant.buying", 30 * SECOND));
        // up to one round before the overtime, or before the end
        int before = 2 * (winningScore - 1) - 1;
        setVariable("attacker_score", winningScore - 1);
        setVariable("defender_score", winningScore - 2);
        for (int round = before + 1; round <= before + 3; ++round) {
            auto shown = round > regular ? before_ + std::to_string(round - regular) + overtimeEnd : before_ + std::to_string(round) + end;
            CHECK(runUntil("bombplant.buying", 20 * SECOND));
            fake::ticks(5);
            CHECK_EQ(roundLine(ann), shown);
            CHECK(runUntil("bombplant.action", 30 * SECOND));
            fake::ticks(5);
            CHECK_EQ(roundLine(ann), shown);
            CHECK(runUntil(!overtime && round == before + 2 ? "bombplant.gameover" : "bombplant.roundend", 130 * SECOND));
            fake::ticks(5);
            CHECK_EQ(roundLine(ann), shown); // the score counts the round, the sidebar still shows it
            if (phase() == "bombplant.gameover") break;
        }
    }
}

TEST("sidebar: the overtime when the match ends because a team has left") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    setVariable("attacker_score", 5);
    setVariable("defender_score", 4);
    fake::leave(cid);
    CHECK(runUntil("bombplant.gameover", 5 * SECOND));
    fake::ticks(5);
    CHECK_EQ(roundLine(ann), "第 2 回合 加時賽");
    CHECK(ann.sidebarTitle.ends_with("§f第 2 回合 §d加時賽")); // the parts keep their colors
}

// ---- the notices before and between the rounds, and the boxes behind those above the hotbar ----

// HINT_WAIT and HINT_COUNT, HINT_ALL and HINT_ABOVE_LAST of tools/rp/gen_rp.py
std::string const WAITING = "§u§a§r", COUNTDOWN = "§u§b§r", BOX = "§t§1§r", BOX_ABOVE = "§t§2§r";

// The box of this player's subtitle (the watching box of the pack): "yellow", "green" or "" and the text in it.
std::pair<std::string, std::string> noticeBox(fake::Actor const& player) {
    std::string text = player.subtitle;
    std::string color;
    for (auto [marker, name] : {std::pair{WAITING, "yellow"}, {COUNTDOWN, "green"}}) {
        auto at = text.find(marker);
        if (at == std::string::npos) continue;
        CHECK_EQ(color, ""); // one box only
        color = name;
        text.erase(at, marker.size());
        CHECK(text.find(marker) == std::string::npos);
    }
    if (auto at = text.find("§q§0§r"); at != std::string::npos) text.erase(at); // the crosshair, and what comes after
    return {color, color.empty() ? "" : text};
}

TEST("notices: waiting and the countdown in the box of the watching bar") {
    using Box   = std::pair<std::string, std::string>;
    Game  game;
    auto& ann = game.attacker("Ann");
    fake::ticks(5);
    CHECK(noticeBox(ann) == Box("yellow", "§f等待玩家  §e1§7 / 10"));
    CHECK(!ann.subtitle.contains("§l")); // not bold
    auto config      = MatchSettings::get();
    config.autoStart = false;
    CHECK(MatchSettings::set(config).corrections.empty());
    fake::ticks(5);
    CHECK(noticeBox(ann) == Box("yellow", "§f等待管理員開始"));
    config.autoStart        = true;
    config.autoStartPlayers = 2;
    CHECK(MatchSettings::set(config).corrections.empty());
    auto& bob = game.attacker("Bob");
    fake::ticks(5);
    CHECK(noticeBox(ann) == Box("yellow", "§f兩隊都需要有人才能開始"));
    fake::leave(bob);
    game.defender("Cid");
    fake::ticks(5);
    auto [color, text] = noticeBox(ann);
    CHECK_EQ(color, "green");
    CHECK(text.starts_with("§f即將開始  §a") && text.ends_with("§7 秒"));
}

TEST("notices: how to open the shop, for the living, and one box only for who watches") {
    using Box = std::pair<std::string, std::string>;
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& moss = spectator("MOSS");
    game.start();
    CHECK(runUntil("bombplant.buying", 30 * SECOND));
    fake::ticks(5);
    // the feather is a glyph of font/glyph_E2.png
    CHECK(noticeBox(ann) == Box("yellow", "§f手持 \uE204 按§e右鍵§f開啟商店"));
    CHECK(noticeBox(cid) == noticeBox(ann));
    CHECK_EQ(noticeBox(moss).first, "");
}

TEST("notices: the hints above the hotbar have a box, the ammunition has none") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5 * SECOND);
    gameEvents::playerHint().emit({ann.player(), "§c此處無法安裝C4", 40});
    fake::ticks(2);
    CHECK_EQ(ann.actionBar, BOX + "§c此處無法安裝C4");
    fake::ticks(3 * SECOND);
    CHECK_EQ(ann.actionBar, "");

    fake::select(ann, 1); // the pistol
    ann.props["player:is_holding_gun"] = true; // the behavior pack does this
    fake::ticks(3 * SECOND);
    CHECK(ann.actionBar.contains("/"));
    CHECK(!ann.actionBar.contains("§t§"));
    // the invincibility is above the ammunition: a box behind all but the last line
    InvincibilitySystem::setInvincible(ann, 100);
    fake::ticks(2);
    CHECK(ann.actionBar.starts_with(BOX_ABOVE + "無敵時間\n"));
    CHECK(!ann.actionBar.contains(BOX));
    // without a gun in the hand it is a hint like the others
    fake::select(ann, 2);
    ann.props["player:is_holding_gun"] = false;
    fake::ticks(2);
    CHECK(ann.actionBar.starts_with(BOX + "無敵時間\n"));
}

// ---- the pause screen ----

// What gen_pause.py shows of a player: "name k/d/a ping", with * for the viewer. Cut out like there, by bytes.
struct PauseRow {
    std::string name;
    std::string shown;
};
std::vector<PauseRow> pauseRows(fake::Actor const& viewer, char kind) {
    std::vector<PauseRow> out;
    auto trimmed = [](std::string text) { return text.erase(0, std::min(text.size(), text.find_first_not_of(' '))); };
    for (auto const& row : viewer.list) {
        if (row[0] != kind) continue;
        CHECK(row.size() > 28u);
        auto name = row.substr(28 + 3); // the color
        out.push_back({name, (row[1] == 'Y' ? "*" : "") + name + " " + trimmed(row.substr(6, 3)) + "/" + trimmed(row.substr(12, 3)) + "/"
            + trimmed(row.substr(18, 3)) + " " + trimmed(row.substr(24, 4))});
    }
    return out;
}
std::string shownIn(fake::Actor const& viewer, char kind) {
    std::string text;
    for (auto const& row : pauseRows(viewer, kind)) text += (text.empty() ? "" : ", ") + row.shown;
    return text;
}
std::string textOf(fake::Actor const& viewer, char kind) { // of S, M and W
    std::string text;
    for (auto row : viewer.list) {
        if (row[0] != kind) continue;
        // Subtracting a text in the pack takes it out wherever it is, not only at the start.
        auto prefix = row.substr(0, kind == 'S' ? 1 : 4);
        for (size_t at; (at = row.find(prefix)) != std::string::npos;) row.erase(at, prefix.size());
        text += (text.empty() ? "" : " | ") + row;
    }
    for (size_t color; (color = text.find("§")) != std::string::npos;) text.erase(color, std::string("§").size() + 1);
    return text;
}

TEST("sidebar: the round is the same when the match ends because a team has left") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5);
    CHECK_EQ(roundLine(ann), "第 1 回合");
    fake::leave(cid);
    CHECK(runUntil("bombplant.gameover", 5 * SECOND));
    fake::ticks(5);
    CHECK_EQ(roundLine(ann), "第 1 回合"); // nobody got a point for it
    CHECK_EQ(textOf(ann, 'S'), "0 : 0");
}

// As the menu does it in the lobby.
void pickTeam(fake::Actor& player, TeamEnum team) {
    MemberManager::chooseTeam(player, team);
    MemberManager::setPlayerTeam(player, team);
}

TEST("pause screen: the lobby shows the teams, but no results") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& eve = fake::join("Eve");
    auto& fay = fake::join("Fay");
    pickTeam(ann, TeamEnum::Attacker);
    pickTeam(cid, TeamEnum::Defender);
    pickTeam(fay, TeamEnum::Spectator);
    fake::ticks(2 * SECOND);
    CHECK_EQ(textOf(ann, 'S'), "等待比賽開始");
    CHECK_EQ(textOf(ann, 'M'), "Melon Map · 爆破模式");
    CHECK_EQ(shownIn(ann, 'H'), "進攻方 // ms");
    CHECK_EQ(shownIn(ann, 'I'), "防守方 // ms");
    CHECK_EQ(shownIn(ann, 'L'), "*Ann // 30");
    CHECK_EQ(shownIn(ann, 'R'), "Cid // 30");
    CHECK_EQ(textOf(ann, 'W'), "自動分配：Eve | 觀戰：Fay");
    CHECK_EQ(shownIn(cid, 'L'), "*Cid // 30");
    CHECK_EQ(shownIn(eve, 'H'), "進攻方 // ms");
    CHECK_EQ(shownIn(eve, 'I'), "防守方 // ms");
}

TEST("pause screen: the names of those who watch are complete") {
    Game  game;
    auto& ann = game.attacker("Ann");
    pickTeam(ann, TeamEnum::Attacker);
    fake::join("William W");
    pickTeam(fake::join("SWAT 7"), TeamEnum::Spectator);
    fake::ticks(2 * SECOND);
    CHECK_EQ(textOf(ann, 'W'), "自動分配：William W | 觀戰：SWAT 7");
}

TEST("pause screen: own team on the left, most kills first, and nothing is sent again without a change") {
    Game  game;
    auto& bob = game.attacker("bob");
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dan = game.defender("Dan");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 30 * SECOND));
    fake::ticks(5 * SECOND); // nobody is protected any more
    CHECK_EQ(shownIn(bob, 'L'), "Ann 0/0/0 30, *bob 0/0/0 30"); // the same number: by name
    int sent = bob.listsSent;
    fake::ticks(20 * SECOND);
    CHECK_EQ(bob.listsSent, sent);

    float x = 0;
    for (auto* player : {&bob, &ann, &dan, &eve}) player->pos.x = x += 20; // out of the way
    shootDown(bob, cid);
    fake::ticks(SECOND);
    CHECK_EQ(MatchStats::get("bob").kills, 1);
    CHECK_EQ(shownIn(bob, 'L'), "*bob 1/0/0 30, Ann 0/0/0 30");
    CHECK_EQ(shownIn(bob, 'R'), "Cid 0/1/0 30, Dan 0/0/0 30");
    CHECK_EQ(textOf(bob, 'S'), "1 : 0");
    CHECK_EQ(textOf(bob, 'M'), "Melon Map · 團隊死鬥");
    CHECK_EQ(shownIn(dan, 'L'), "Cid 0/1/0 30, *Dan 0/0/0 30");
    CHECK_EQ(shownIn(dan, 'R'), "bob 1/0/0 30, Ann 0/0/0 30");
    CHECK_EQ(textOf(dan, 'S'), "0 : 1");
    // who watches has no own team
    CHECK_EQ(shownIn(eve, 'H'), "進攻方 K/D/A ms");
    CHECK_EQ(shownIn(eve, 'L'), "bob 1/0/0 30, Ann 0/0/0 30");
    CHECK_EQ(textOf(eve, 'W'), "觀戰：Eve");

    // the ping: rounded, and not at once
    sent     = ann.listsSent;
    ann.ping = 31;
    fake::ticks(10 * SECOND);
    CHECK_EQ(ann.listsSent, sent);
    ann.ping = 212;
    fake::ticks(10 * SECOND);
    CHECK_EQ(shownIn(bob, 'L'), "*bob 1/0/0 30, Ann 0/0/0 210");
}

TEST("pause screen: after the switch of sides the own team is still on the left") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(SECOND);
    CHECK_EQ(shownIn(ann, 'H'), "進攻方 K/D/A ms");
    CHECK_EQ(textOf(ann, 'M'), "Melon Map · 爆破模式 · 第 1 回合");
    setVariable("attacker_score", 2);
    MemberManager::switchSides();
    fake::ticks(SECOND);
    CHECK_EQ(shownIn(ann, 'H'), "防守方 K/D/A ms");
    CHECK_EQ(shownIn(ann, 'L'), "*Ann 0/0/0 30");
    CHECK_EQ(textOf(ann, 'S'), "0 : 2");
    CHECK_EQ(shownIn(cid, 'R'), "Ann 0/0/0 30");
}

TEST("pause screen: no name is shortened, the long ones get smaller letters") {
    Game  game;
    auto& ann = game.attacker("Ann");
    pickTeam(ann, TeamEnum::Attacker);
    for (auto [name, size] : {
             std::pair{"TwelveLetter", 'a'}, std::pair{"WWWWWWWWWWWWWWWW", 'b'},
             std::pair{"十二個中文字的玩家名稱喔", 'c'}, std::pair{"十六個中文字的玩家名稱喔喔喔喔喔", 'd'},
         }) {
        auto& player = game.defender(name);
        pickTeam(player, TeamEnum::Defender);
        fake::ticks(2 * SECOND);
        auto row = std::ranges::find_if(ann.list, [&](std::string const& text) { return text.ends_with(name); });
        CHECK(row != ann.list.end());
        if (row != ann.list.end()) CHECK_EQ(row->substr(2, 1), std::string(1, size));
        fake::leave(player);
    }
    pickTeam(game.defender("§cRed\nName 100%"), TeamEnum::Defender);
    fake::ticks(2 * SECOND);
    CHECK_EQ(shownIn(ann, 'R'), "cRedName 100％ // 30");
}

TEST("kill messages: weapon, head shot, and whom it is about") {
    Game  game;
    auto& king = game.attacker("KING_ROMP"); // here every letter counts
    auto& lion = game.defender("LION_HQS");
    auto& moss = game.defender("MOSS");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(king.bossBar, "");
    shootDown(king, lion);
    CHECK_EQ(feedOf(king).lines.size(), 1u);
    // the icon of the gun, the skull of a head shot behind it
    CHECK_EQ(newest(king).text, "§6KING_ROMP  §f\uE210\uE211 \uE202  §bLION_HQS");
    CHECK_EQ(newest(moss).text, newest(king).text);
    CHECK(newest(king).own);
    CHECK(newest(lion).own);
    CHECK(!newest(moss).own);
}

TEST("kill messages: every weapon has an icon of its own, joined from one to three parts") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    // As WEAPON_ICONS of tools/rp/gen_glyphs.py.
    std::pair<char const*, char const*> const icons[] = {
        {"glock17", "\uE210\uE211"}, {"usp_s", "\uE212\uE213\uE214"}, {"deagle", "\uE215\uE216"},
        {"skorpion", "\uE217\uE218"}, {"ump45", "\uE219\uE21A"}, {"p90", "\uE21B\uE21C\uE21D"},
        {"sawed_off", "\uE21E\uE21F\uE220"}, {"ak47", "\uE221\uE222\uE223"}, {"m4a4", "\uE224\uE225\uE226"},
        {"mdr", "\uE227\uE228\uE229"}, {"sg200", "\uE22A\uE22B\uE22C"}, {"m249", "\uE22D\uE22E\uE22F"},
        {"ssg08", "\uE230\uE231\uE232"}, {"awp", "\uE233\uE234\uE235"}, {"knife", "\uE236\uE237"},
        {"fragmentation", "\uE238"}, {"incendiary_grenade", "\uE239"}, {"flashbang", "\uE23A"}, {"smoke_grenade", "\uE23B"},
    };
    for (auto [weapon, icon] : icons) {
        std::string const id = weapon;
        Vec3 const        place{};
        KillFeed::pushDeath({cid.player(), &ann.player(), false, id, place});
        fake::ticks(2);
        CHECK_EQ(newest(ann).text, std::string("§6Ann  §f") + icon + "  §bCid");
        KillFeed::shutdown();
        fake::ticks(2);
    }
}

TEST("kill messages: the own grenade, the deaths nobody is credited with, and those without a weapon") {
    Game        game;
    auto&       ann = game.attacker("Ann");
    game.defender("Cid");
    auto& bob = game.attacker("Bob");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    Vec3 const  place{};
    auto        shown = [&](Player* attacker, std::string const& weapon) {
        KillFeed::pushDeath({ann.player(), attacker, false, weapon, place});
        fake::ticks(2);
        auto text = newest(ann).text;
        KillFeed::shutdown();
        fake::ticks(2);
        return text;
    };
    CHECK_EQ(shown(&ann.player(), "fragmentation"), "§6Ann §7被自己的投擲物擊殺  §f\uE238");
    CHECK_EQ(shown(&ann.player(), ""), "§6Ann §7被自己的投擲物擊殺");
    CHECK_EQ(shown(nullptr, "incendiary_grenade"), "§f\uE239  §6Ann");
    CHECK_EQ(shown(nullptr, "c4"), "§f\uE200\uE201  §6Ann");
    CHECK_EQ(shown(&bob.player(), ""), "§6Bob §f擊殺 §6Ann");
}

TEST("kill messages: the knife is an icon") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    DamageSystem::applyPlayerDamage(ann, cid, 1000, "knife");
    fake::ticks(2);
    CHECK_EQ(newest(ann).text, "§6Ann  §f\uE236\uE237  §bCid");
}

TEST("kill messages: never longer than the client accepts") {
    Game                      game;
    auto&                     king = game.attacker("SixteenLetters_A");
    std::vector<fake::Actor*> victims;
    for (int i = 1; i <= 6; ++i) victims.push_back(&game.defender("SixteenLetters_" + std::to_string(i)));
    auto& moss = spectator("MOSS");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    size_t longest = 0;
    bool   rowsFit = true;
    auto   check   = events::tick().subscribe([&] {
        for (auto* player : {&king, &moss}) {
            longest   = std::max(longest, (size_t)std::ranges::count_if(player->bossBar, [](char c) { return (c & 0xC0) != 0x80; }));
            auto feed = feedOf(*player);
            rowsFit   = rowsFit && feed.rows == (int)feed.lines.size();
        }
    });
    for (auto* victim : victims) {
        DamageSystem::applyPlayerDamage(king, *victim, 1000, "ssg08", true);
        fake::ticks(1 * SECOND);
    }
    CHECK(newest(king).text.contains("SixteenLetters_6")); // the old ones go first
    CHECK(newest(king).own);
    CHECK(feedOf(moss).lines.size() >= 3u);
    fake::ticks(12 * SECOND); // fading
    CHECK(longest > 128);
    CHECK(longest <= 256); // one more, and the client leaves the server
    CHECK(rowsFit);
    CHECK_EQ(king.bossBar, "");
    events::tick().unsubscribe(check);
}

TEST("kill messages: five lines, ten seconds each") {
    Game                      game;
    auto&                     king = game.attacker("KING_ROMP");
    std::vector<fake::Actor*> victims;
    for (int i = 1; i <= 9; ++i) victims.push_back(&game.defender("Victim" + std::to_string(i)));
    auto& moss = spectator("MOSS");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    std::map<std::string, int> visible; // victim -> ticks
    std::map<std::string, int> solid;   // before it fades
    int                        most = 0;
    bool                       rowsFit = true, fadesInOrder = true;
    auto count = events::tick().subscribe([&, fades = std::map<std::string, int>{}]() mutable {
        auto feed = feedOf(moss);
        most      = std::max(most, (int)feed.lines.size());
        rowsFit   = rowsFit && feed.rows == (int)feed.lines.size();
        for (auto const& line : feed.lines) {
            auto name = line.text.substr(line.text.find("Victim"), 7);
            ++visible[name];
            if (line.fade == 0) ++solid[name];
            if (line.fade < std::exchange(fades[name], line.fade)) fadesInOrder = false;
        }
    });

    // one every second: the sixth pushes the first one out
    for (int i = 0; i < 7; ++i) {
        fake::hurt(*victims[i], &king.player(), 100);
        fake::ticks(1 * SECOND);
    }
    CHECK_EQ(feedOf(moss).lines.size(), 5u);
    CHECK(newest(moss).text.contains("Victim7")); // at the bottom
    fake::ticks(12 * SECOND);
    CHECK_EQ(moss.bossBar, "");
    CHECK_EQ(visible["Victim1"], 5 * SECOND);
    CHECK_EQ(visible["Victim2"], 5 * SECOND);
    for (auto name : {"Victim3", "Victim5", "Victim7"}) {
        CHECK(std::abs(visible[name] - 10 * SECOND) <= 1);
        CHECK(std::abs(solid[name] - (int)(7.5 * SECOND)) <= 5);
    }

    // both in the same tick
    fake::hurt(*victims[7], &king.player(), 100);
    fake::hurt(*victims[8], &king.player(), 100);
    fake::ticks(10);
    CHECK_EQ(feedOf(moss).lines.size(), 2u);
    CHECK_EQ(most, 5);
    CHECK(rowsFit);
    CHECK(fadesInOrder);

    // nothing stays when the plugin is disabled
    events::tick().unsubscribe(count);
    CHECK(moss.title.starts_with("xbfhud:"));
    CHECK(!moss.sidebar.empty());
    fake::disable();
    CHECK_EQ(moss.bossBar, "");
    CHECK_EQ(moss.title, " ");
    CHECK(moss.sidebar.empty());
}

// ---- the crosshair ----

TEST("crosshair: in the lobby and the match, but not with a sniper rifle at the hip or the reticle of a scope") {
    auto  shown = [](fake::Actor const& player) { return player.subtitle.contains("§q§0§r"); };
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    fake::ticks(2);
    CHECK(shown(ann));
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(shown(ann));
    for (auto const* gun : {"ak47", "ssg08", "awp"}) {
        bool sniper = gun != std::string("ak47"), ownReticle = gun == std::string("ssg08");
        CHECK(!LoadoutManager::setPrimaryFree(ann, gun));
        fake::select(ann, 1);
        fake::ticks(2);
        CHECK(shown(ann));
        fake::select(ann, 0);
        fake::ticks(3 * SECOND);
        CHECK_EQ(shown(ann), !sniper);
        if (!sniper) continue;
        fake::use(ann);
        fake::ticks(4);
        CHECK_EQ(shown(ann), !ownReticle);
        fake::release(ann);
        fake::ticks(2);
        CHECK(!shown(ann));
    }
    CHECK(shown(cid));
}

TEST("crosshair: sent again when the client has loaded") {
    Game  game;
    auto& ann = beginToJoin("Ann");
    fake::ticks(5);
    ann.title.clear(); // lost, both
    ann.subtitle.clear();
    events::playerJoin().emit(ann);
    fake::ticks(2);
    CHECK_EQ(ann.title, " ");
    CHECK(ann.subtitle.contains("§q§0§r"));
}

// ---- what is sent: every title makes the client work out the whole bar and the map again ----

TEST("titles: a mark at the crosshair is sent as a subtitle alone") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5 * SECOND);

    int        subtitles = 0;
    auto const before    = ann.subtitlesSent;
    for (int tick = 0; tick < 2 * SECOND; ++tick) {
        if (tick % SECOND == 0) DamageSystem::applyPlayerDamage(ann, cid, 1, "ak47", false);
        auto title = ann.title, subtitle = ann.subtitle;
        int  sent  = ann.titlesSent;
        fake::ticks(1);
        CHECK_EQ(ann.titlesSent - sent, ann.title != title ? 1 : 0);
        if (ann.title == title && ann.subtitle != subtitle) ++subtitles;
    }
    CHECK(subtitles >= 6); // two hits: three steps and the end each, some of them together with a new title
    CHECK_EQ(ann.subtitlesSent - before, subtitles);
}

TEST("titles: hundredths and moving players change the bar at most every third tick") {
    for (bool deathmatch : {false, true}) {
        Game game;
        if (deathmatch) game.setMode(GameModeEnum::Deathmatch);
        auto& ann = game.attacker("Ann");
        auto& bob = game.attacker("Bob");
        game.defender("Cid");
        game.start();
        CHECK(runUntil(deathmatch ? "deathmatch.action" : "bombplant.action", 30 * SECOND));
        for (int tick = 0; tick < 600 * SECOND && !barOf(ann).time.starts_with("14."); ++tick) fake::ticks(1);
        int sent = ann.titlesSent;
        for (int tick = 0; tick < 9 * SECOND; ++tick) {
            bob.pos.x += 0.4f;
            ann.rot.y += 25;
            fake::ticks(1);
        }
        int titles = ann.titlesSent - sent;
        CHECK(barOf(ann).time.contains('.'));
        if (titles > 9 * SECOND / 3 + 1 || titles < 9 * SECOND / 3 - 1) fail(__FILE__, __LINE__, std::to_string(titles) + " titles in 9 s");
    }
}

TEST("titles: a countdown that is over stands at zero, whenever it began") {
    for (int late = 0; late < 3; ++late) {
        for (bool deathmatch : {false, true}) {
            Game game;
            if (deathmatch) game.setMode(GameModeEnum::Deathmatch);
            auto& ann = game.attacker("Ann");
            game.defender("Cid");
            fake::ticks(late);
            game.start();
            CHECK(runUntil(deathmatch ? "deathmatch.pre_start" : "bombplant.action", 30 * SECOND));
            std::string last, next = deathmatch ? "deathmatch.action" : "bombplant.roundend";
            for (int tick = 0; tick < 130 * SECOND && phase() != next; ++tick) {
                fake::ticks(1);
                if (auto time = barOf(ann).time; time.contains('.')) last = time;
            }
            CHECK_EQ(last, "00.00");
        }
    }
}

TEST("titles: in the lobby the text brings its title again, which may have been lost") {
    Game  game;
    auto& ann = game.attacker("Ann");
    fake::ticks(5);
    ann.title.clear();
    ann.subtitle.clear();
    game.defender("Cid"); // changes the text
    fake::ticks(2 * SECOND);
    CHECK_EQ(ann.title, " ");
    CHECK(ann.subtitle.contains("§q§0§r"));
}
