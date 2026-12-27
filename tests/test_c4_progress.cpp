// What the team sees while one of them plants or defuses the C4 (ui/hud/components/C4Progress.h).

#include "GameTest.h"

#include "xbf/api/Items.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/ui/hud/components/C4Progress.h"

#include <algorithm>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

std::string withoutCodes(std::string text) {
    for (size_t at; (at = text.find("§")) != std::string::npos;) text.erase(at, std::string("§").size() + 1);
    std::erase(text, C4Progress::FILLER); // the resource pack does it, too
    return text;
}

struct Seen {
    bool        shown = false, own = false, defusing = false;
    int         step  = 0;
    std::string text; // without colors
    std::string rest; // of the subtitle
};

// Reads the subtitle like ui/hud_screen.json (tools/rp/gen_rp.py C4_...).
Seen seenBy(fake::Actor const& player) {
    std::string const head = "§u§8", ownHead = "§u§9", code = "§";
    Seen              seen;
    seen.rest = player.subtitle;
    seen.own  = player.subtitle.starts_with(ownHead);
    if (!seen.own && !player.subtitle.starts_with(head)) {
        CHECK(!player.subtitle.contains(head) && !player.subtitle.contains(ownHead));
        return seen;
    }
    CHECK(player.subtitle.size() >= (size_t)C4Progress::LEAD);
    seen.shown  = true;
    size_t at   = head.size();
    auto   next = [&] {
        CHECK_EQ(player.subtitle.substr(at, code.size()), code);
        at += code.size() + 1;
        return player.subtitle[at - 1];
    };
    seen.defusing = next() == 'b';
    for (int bit = 0; bit < C4Progress::STEP_BITS; ++bit) seen.step = 2 * seen.step + (next() == 'b');
    CHECK_EQ(next(), 'r');
    seen.text = withoutCodes(player.subtitle.substr(at, C4Progress::LEAD - at));
    seen.rest = player.subtitle.substr(C4Progress::LEAD);
    return seen;
}

bool sees(fake::Actor const& player) { return seenBy(player).shown && !seenBy(player).own; } // a teammate's
bool seesOwn(fake::Actor const& player) { return seenBy(player).own; }

void makeBombSite(Vec3 const& at) {
    fake::world().blocks[{(int)std::floor(at.x), 80, (int)std::floor(at.z)}] = "minecraft:redstone_block";
}

void hold(fake::Actor& player, char const* item) {
    fake::select(player, findItem(player, item).value_or(3));
    fake::ticks(1 * SECOND); // raised
    fake::use(player);
}

void die(fake::Actor& player) {
    fake::hurt(player, nullptr, 1000);
    fake::ticks(2);
    fake::respawn(player);
    fake::ticks(5);
}

// Two against two, and somebody who only spectates. Everybody is far away from everybody else.
struct Round : Game {
    fake::Actor &ann = attacker("Ann"), &bob = attacker("Bob"), &cid = defender("Cid"), &dee = defender("Dee"), &sue = fake::join("Sue");
    fake::Actor *planter = nullptr, *mate = nullptr;
    Round() {
        MemberManager::chooseTeam(sue, TeamEnum::Spectator);
        start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(MemberManager::isWatching(sue));
        float x = 0;
        for (auto* player : {&ann, &bob, &cid, &dee}) player->pos = Vec3{x += 100, 86, 0};
        planter = fake::countItems(ann, ItemIds::C4) ? &ann : &bob;
        mate    = planter == &ann ? &bob : &ann;
        makeBombSite(planter->pos);
    }
    void planted() {
        hold(*planter, ItemIds::C4);
        CHECK(runUntil("bombplant.c4planted", 5 * SECOND));
        fake::release(*planter);
        cid.pos = planter->pos;
    }
    // Somebody is at it, and the rest of the team sees it.
    fake::Actor& begin(bool defusing) {
        if (defusing) planted();
        auto& worker = defusing ? cid : *planter;
        hold(worker, defusing ? ItemIds::Defuser : ItemIds::C4);
        fake::ticks(2 * SECOND);
        CHECK(sees(defusing ? dee : *mate));
        CHECK(seesOwn(worker));
        return worker;
    }
    bool anybody() { return std::ranges::any_of(fake::ofType("minecraft:player"), [](auto* player) { return sees(*player); }); }
    bool anybodyOwn() { return std::ranges::any_of(fake::ofType("minecraft:player"), [](auto* player) { return seesOwn(*player); }); }
};

} // namespace

TEST("c4 progress: the rest of the team sees who plants and how far, the enemies get nothing") {
    Round game;
    hold(*game.planter, ItemIds::C4);
    int last = 0;
    fake::ticks(3);
    for (int tick = 0; tick < 60; ++tick) {
        auto seen = seenBy(*game.mate);
        CHECK(seen.shown && !seen.defusing);
        CHECK_EQ(seen.text, game.planter->name + " 安裝中");
        CHECK(seen.step >= last);
        last = seen.step;
        CHECK(sees(game.sue));
        auto own = seenBy(*game.planter);
        CHECK(own.own && !own.defusing);
        CHECK_EQ(own.text, "安裝中"); // no space at either end: it would not be in the middle
        CHECK_EQ(own.step, seen.step);
        CHECK(own.rest.starts_with("§q§0§r")); // the crosshair
        for (auto* player : {game.planter, game.mate}) CHECK(!player->actionBar.contains("|"));
        for (auto* enemy : {&game.cid, &game.dee}) CHECK(!enemy->subtitle.contains("§u§") && !enemy->subtitle.contains(game.planter->name));
        fake::ticks(1);
    }
    CHECK(last >= 26 && last <= 31);
    CHECK(runUntil("bombplant.c4planted", 2 * SECOND));
    CHECK(!game.anybody());
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4 progress: the same for the defenders while one of them defuses") {
    Round game;
    game.planted();
    hold(game.cid, ItemIds::Defuser);
    fake::ticks(3 * SECOND);
    auto seen = seenBy(game.dee);
    CHECK(seen.shown && seen.defusing);
    CHECK_EQ(seen.text, "Cid 拆除中");
    CHECK(seen.step >= 14 && seen.step <= 16); // half of it
    CHECK(sees(game.sue));
    for (auto* other : {&game.ann, &game.bob, &game.cid}) CHECK(!sees(*other));
    CHECK(seesOwn(game.cid));
    CHECK_EQ(seenBy(game.cid).text, "拆除中");
    CHECK(!game.cid.actionBar.contains("|"));
    for (auto* enemy : {&game.ann, &game.bob}) CHECK(!enemy->subtitle.contains("Cid"));
    for (int tick = 0; tick < 4 * SECOND && !fake::ofType(EntityIds::PlantedC4).empty(); ++tick) fake::ticks(1);
    fake::ticks(2);
    CHECK(!game.anybody() && !seesOwn(game.cid)); // defused
}

TEST("c4 progress: the round is decided, but the planter goes on and still sees the own bar") {
    Round game;
    game.cid.health = game.dee.health = 1;
    die(game.cid);
    hold(*game.planter, ItemIds::C4);
    fake::ticks(5);
    fake::hurt(game.dee, nullptr, 1000);
    CHECK(runUntil("bombplant.roundend", 2 * SECOND));
    fake::ticks(2);
    CHECK(seesOwn(*game.planter));
    CHECK(!game.anybody());
}

TEST("c4 progress: gone at once, however it ends") {
    for (bool defusing : {false, true}) {
        for (auto how : {"release", "death", "leave", "move", "round", "stop", "disable"}) {
            Round       game;
            auto&       worker = game.begin(defusing);
            std::string way    = how;
            if (way == "release") fake::release(worker);
            if (way == "death") die(worker);
            if (way == "leave") fake::leave(worker);
            if (way == "move") worker.pos = math::add(worker.pos, Vec3{9, 0, 0});
            if (way == "round") { // the button is still held
                if (defusing) {
                    PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
                } else {
                    die(game.cid);
                    fake::hurt(game.dee, nullptr, 1000);
                    fake::ticks(2);
                    fake::respawn(game.dee);
                    fake::ticks(6);
                }
            }
            if (way == "stop") game.stop(false);
            if (way == "disable") fake::disable();
            fake::ticks(2);
            bool own = way != "round" && way != "stop" && game.anybodyOwn(); // these take some ticks to end the work itself
            if (game.anybody() || own) fail(__FILE__, __LINE__, std::string(defusing ? "defusing, " : "planting, ") + way);
            fake::ticks(1 * SECOND);
            CHECK(!game.anybody());
            CHECK(!game.anybodyOwn() || way == "round");
            CHECK_EQ(fake::logged("E "), 0);
        }
    }
}

TEST("c4 progress: begins again from the start, and names the one who takes over") {
    Round game;
    auto& cid = game.begin(true);
    game.dee.pos = cid.pos;
    hold(game.dee, ItemIds::Defuser);
    fake::ticks(2);
    CHECK(seenBy(game.dee).text == "Cid 拆除中"); // waits
    CHECK(game.dee.actionBar.contains("隊友正在拆除 C4"));
    fake::release(cid);
    fake::ticks(3);
    CHECK_EQ(seenBy(cid).text, "Dee 拆除中");
    CHECK(seenBy(cid).step <= 1);
    CHECK(!sees(game.dee));
}

TEST("c4 progress: the dead see that of their own team, not over the place of their death, and once") {
    Round game;
    die(*game.mate);
    die(game.dee);
    hold(*game.planter, ItemIds::C4);
    fake::ticks(5);
    for (int tick = 0; tick < 1 * SECOND; ++tick, fake::ticks(1)) CHECK(sees(*game.mate) != TeammateView::deathAge(*game.mate).has_value());
    fake::ticks(1 * SECOND);
    CHECK(TeammateView::watchedBy(*game.mate) == &game.planter->player()); // the only one
    auto seen = seenBy(*game.mate);
    CHECK(seen.shown);
    CHECK(seen.rest.contains("正在觀戰") && seen.rest.starts_with("§u§1§r")); // the resource pack finds it behind the bar
    CHECK(!game.mate->actionBar.contains("||||"));
    CHECK(!sees(game.dee));
    CHECK(seenBy(game.dee).rest.contains("正在觀戰"));
}

TEST("c4 progress: a bot is a teammate like the others, and a long name does not push anything out of its place") {
    Round game;
    game.planter->name = "一二三四五六七八九十一二三四五六七八九十";
    game.begin(false);
    auto text = seenBy(*game.mate).text;
    CHECK(text.starts_with("一二三四五六七八九十一二三四五六…"));
    CHECK(text.ends_with("… 安裝中"));
    for (std::string name : {"A", "Al", "Ali", "Alic", "Steve GHS 100%"}) {
        game.planter->name = name;
        fake::ticks(4);
        CHECK_EQ(seenBy(*game.mate).text, name + " 安裝中");
        CHECK(seenBy(*game.mate).rest.starts_with("§q§0§r")); // the crosshair
    }
}

TEST("c4 progress: at most every third tick a subtitle, and no title for it") {
    for (bool defusing : {false, true}) {
        Round game;
        if (defusing) game.planted();
        fake::ticks(8 * SECOND); // the notifications are over
        auto& worker = defusing ? game.cid : *game.planter;
        for (auto* viewer : {&worker, defusing ? &game.dee : game.mate}) {
            hold(worker, defusing ? ItemIds::Defuser : ItemIds::C4);
            fake::ticks(2);
            int const titlesBefore = viewer->titlesSent, subtitlesBefore = viewer->subtitlesSent;
            int       newTitles = 0, changes = 0;
            for (int tick = 0; tick < 3 * SECOND; ++tick) {
                auto title = viewer->title, subtitle = viewer->subtitle;
                fake::ticks(1);
                newTitles += viewer->title != title;
                changes += viewer->subtitle != subtitle;
            }
            CHECK_EQ(viewer->titlesSent - titlesBefore, newTitles); // only when the match bar itself has changed
            CHECK(changes >= 14 && changes <= 21);
            CHECK(viewer->subtitlesSent - subtitlesBefore <= changes);
            fake::release(worker);
            fake::ticks(5);
        }
    }
}
