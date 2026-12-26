// What the players see during a match: the bar at the top with its notifications, and the kill messages.

#include "GameTest.h"

#include "xbf/api/Events.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/util/Lang.h"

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
    "c4.planted.title", "game.switch_side.title", "game.overtime.title", "match.loading",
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
        if (bar.error.empty() && fake::world().sidebar.empty()) bar.error = "no sidebar";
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
        if (key != "game.overtime.title") known.insert(L::translate(key, 2, 3));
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
    CHECK(reads(king, "加時賽"));
    CHECK(reads(king, "購買階段"));
    fake::ticks(6 * SECOND);
    CHECK(!reads(king, "加時賽"));
    CHECK(reads(king, "購買階段"));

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
        if (!cid.actionBar.contains("重生倒數")) ++missing;
        if (before != cid.actionBar) ++seconds;
        before = cid.actionBar;
    }
    CHECK_EQ(missing, 0);
    CHECK_EQ(seconds, 5);
}

TEST("sidebar: map and mode share a line, and ten players take twelve lines") {
    Game  game;
    auto  sidebar = [] { return fake::world().sidebar; };
    auto& ann     = game.attacker("Ann");
    fake::ticks(5);
    CHECK_EQ(phase(), "bombplant.idle");
    CHECK_EQ(sidebar().size(), 3u);
    CHECK_EQ(sidebar().front(), "§aMelon Map§f · §e爆破模式");

    for (int i = 2; i <= 5; ++i) game.attacker("Attacker" + std::to_string(i));
    for (int i = 1; i <= 5; ++i) game.defender("Defender" + std::to_string(i));
    for (auto [mode, action, name] : {
             std::tuple{GameModeEnum::BombPlant, "bombplant.action", "爆破模式"},
             std::tuple{GameModeEnum::Deathmatch, "deathmatch.action", "團隊死鬥"},
         }) {
        if (mode != GameModeEnum::BombPlant) {
            game.stop(false);
            fake::ticks(10);
            game.setMode(mode);
        }
        game.start();
        CHECK(runUntil(action, 30 * SECOND));
        fake::ticks(5);
        // the height that tools/rp/gen_rp.py counts on
        CHECK_EQ(sidebar().size(), 12u);
        CHECK_EQ(sidebar()[0], "§aMelon Map§f · §e" + std::string(name));
        CHECK_EQ(sidebar()[1], "§f房間人數: §e10");
        CHECK(sidebar()[2].contains("Defender1"));
        CHECK(sidebar().back().contains("Attacker5"));
    }
    CHECK(!ann.title.empty());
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
    CHECK_EQ(newest(king).text, "§6KING_ROMP §f擊殺 §bLION_HQS §7(Glock17 §f\xEE\x88\x82§7)");
    CHECK_EQ(newest(moss).text, newest(king).text);
    CHECK(newest(king).own);
    CHECK(newest(lion).own);
    CHECK(!newest(moss).own);
}

TEST("kill messages: the knife is an icon") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    DamageSystem::applyPlayerDamage(ann, cid, 1000, "knife");
    fake::ticks(2);
    CHECK_EQ(newest(ann).text, "§6Ann §f擊殺 §bCid §7(§f\xEE\x88\x83§7)");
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
    CHECK(!fake::world().sidebar.empty());
    fake::disable();
    CHECK_EQ(moss.bossBar, "");
    CHECK_EQ(moss.title, " ");
    CHECK(fake::world().sidebar.empty());
}
