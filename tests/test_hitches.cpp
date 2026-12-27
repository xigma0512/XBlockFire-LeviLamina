// The log of the moments at which the server held everybody up.

#include "GameTest.h"

#include "xbf/api/HitchLog.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Signal.h"
#include "xbf/game/command/handlers/Hitches.h"
#include "xbf/game/util/Lifetime.h"

#include <optional>
#include <string>

using namespace xbf;
using Kind = Hitch::Kind;

namespace {

bool contains(std::string const& text, std::string const& part) { return text.find(part) != std::string::npos; }

// A server with a tick every 50 ms.
struct Server {
    HitchLog              log;
    double                now    = 1000;
    int                   scenes = 0;
    std::vector<HitchLog::Line> lines;

    // The main loop: `before` ms of packets, then a tick of `tick` ms (none: no level tick in this pass).
    void pass(double before, std::optional<double> tick = {}) {
        log.beginPass(now);
        now += before;
        if (tick) {
            log.beginTick(now);
            now += *tick;
            log.endTick(now);
        }
        auto line = log.endPass(now, {}, [&] {
            ++scenes;
            return Hitch::Scene{true, "bombplant.action", 3, 7};
        });
        if (line) lines.push_back(*line);
    }
    void sleep(double ms) { now += ms; }
    // Healthy ticks of 4 ms
    void ticks(int count) {
        for (; count > 0; --count) {
            pass(0, 4);
            sleep(46);
        }
    }
};

} // namespace

TEST("hitches: a server on time writes nothing and does not ask what goes on") {
    Server server;
    server.ticks(100);
    server.pass(0, 25); // exactly the limit
    server.sleep(50);   // 75 ms from tick to tick, exactly the other one
    server.ticks(100);
    CHECK_EQ(server.lines.size(), 0u);
    CHECK_EQ(server.scenes, 0);
    CHECK(server.log.recent(server.now).empty());
}

TEST("hitches: a slow tick is one hitch, not a late tick after it, too") {
    Server server;
    server.ticks(3);
    server.pass(1, 110);
    server.ticks(30);
    CHECK_EQ(server.lines.size(), 1u);
    auto const& hitch = server.lines.at(0).hitch;
    CHECK(hitch.kind == Kind::Slow);
    CHECK_EQ(hitch.ms, 111.0);
    CHECK_EQ(hitch.busyMs, 110.0);
    CHECK_EQ(hitch.scene.phase, "bombplant.action");
    CHECK_EQ(server.lines.at(0).more, 0);
}

TEST("hitches: a slow pass is one hitch, also without a tick or with the late tick in it") {
    Server server;
    server.ticks(3);
    server.pass(100); // packets
    server.ticks(30);
    CHECK_EQ(server.lines.size(), 1u);
    CHECK_EQ(server.lines.at(0).hitch.busyMs, 0.0);

    server.pass(100, 4); // the packets are handled right before the tick
    server.sleep(46);
    server.ticks(30);
    CHECK_EQ(server.lines.size(), 2u);
    CHECK(server.lines.at(1).hitch.kind == Kind::Slow);
    CHECK_EQ(server.lines.at(1).hitch.ms, 104.0);
}

TEST("hitches: a tick that comes late although the server did little") {
    Server server;
    server.ticks(3);
    server.sleep(100);
    server.pass(2);
    server.ticks(30);
    CHECK_EQ(server.lines.size(), 1u);
    auto const& hitch = server.lines.at(0).hitch;
    CHECK(hitch.kind == Kind::LateTick);
    CHECK_EQ(hitch.ms, 152.0);
    CHECK_EQ(hitch.busyMs, 6.0); // the tick before and the packets
}

TEST("hitches: a slow pass does not hide that much more time was lost") {
    Server server;
    server.ticks(3);
    server.pass(0, 30);
    server.sleep(470);
    server.ticks(30);
    CHECK_EQ(server.log.recent(server.now).size(), 2u);
    CHECK_EQ(server.log.recent(server.now).back().ms, 500.0);
}

TEST("hitches: a pass that is only slow together with its tick is no late tick, too") {
    Server server;
    server.ticks(3);
    server.sleep(6);
    server.pass(20, 10); // 76 ms after the last tick, 20 of them in this pass
    server.sleep(40);
    server.ticks(30);
    CHECK_EQ(server.log.recent(server.now).size(), 1u);
    CHECK(server.log.recent(server.now).at(0).kind == Kind::Slow);
}

TEST("hitches: several ticks in one pass") {
    Server server;
    server.ticks(3);
    server.log.beginPass(server.now);
    for (int i = 0; i < 3; ++i) { // the server catches up
        server.log.beginTick(server.now);
        server.now += 80;
        server.log.endTick(server.now);
    }
    server.log.endPass(server.now, {}, [] { return Hitch::Scene{}; });
    auto recent = server.log.recent(server.now);
    CHECK_EQ(recent.size(), 1u);
    CHECK_EQ(recent.at(0).ms, 240.0);
    CHECK_EQ(recent.at(0).busyMs, 240.0);
}

TEST("hitches: the worst one is the one that lost the most time, not the largest number") {
    Server server;
    server.pass(0, 30); // the first line
    server.sleep(20);
    server.pass(0, 70);
    server.sleep(10);
    server.ticks(1);
    server.sleep(32);
    server.ticks(40); // 82 ms from tick to tick: 32 too many
    CHECK_EQ(server.lines.size(), 2u);
    CHECK_EQ(server.lines.at(1).hitch.ms, 70.0);
    CHECK_EQ(server.lines.at(1).more, 1);
}

TEST("hitches: a piece of the plugin is only named when it took some time") {
    HitchLog log;
    work::Summary plugin{3, {work::Place::current(), 2.9}, {work::Place::current(), 0.4}};
    log.beginPass(0);
    log.endPass(40, plugin, [] { return Hitch::Scene{}; });
    CHECK_EQ(log.recent(40).at(0).plugin.longest.ms, 2.9);
    CHECK_EQ(log.recent(40).at(0).plugin.inner.ms, 0.0);
    plugin.longest.ms = 0.02;
    log.beginPass(100);
    log.endPass(140, plugin, [] { return Hitch::Scene{}; });
    CHECK_EQ(log.recent(140).at(1).plugin.longest.ms, 0.0);
}

TEST("hitches: at most one line per second, with the longest and the number of the others") {
    Server server;
    server.pass(0, 40);
    for (int i = 0; i < 9; ++i) server.pass(0, i == 4 ? 90 : 30); // 0.33 s
    CHECK_EQ(server.lines.size(), 1u);
    CHECK_EQ(server.lines.at(0).hitch.ms, 40.0);

    server.ticks(40); // nothing new: the rest is still written
    CHECK_EQ(server.lines.size(), 2u);
    CHECK_EQ(server.lines.at(1).hitch.ms, 90.0);
    CHECK_EQ(server.lines.at(1).more, 8);

    double const start = server.now;
    server.lines.clear();
    while (server.now < start + 10'000) server.pass(0, 60);
    CHECK(server.lines.size() >= 9 && server.lines.size() <= 11);
}

TEST("hitches: they are kept for 20 seconds") {
    Server server;
    server.pass(0, 40);
    double const first = server.now;
    server.now         = first + 10'000;
    server.pass(30);
    CHECK_EQ(server.log.recent(first + 20'000).size(), 2u);
    CHECK_EQ(server.log.recent(first + 20'001).size(), 1u);
    CHECK_EQ(server.log.recent(server.now + 20'001).size(), 0u);
}

TEST("hitches: the longest piece of the plugin's work, and what it spent the time on") {
    fake::reset();
    // the fake clock only moves with the 10 ms steps
    auto spend = [](int steps) {
        for (; steps > 0; steps -= 5) preciseClock::onLevelTick();
    };
    Signal<> signal;
    signal.subscribe([&] { spend(5); });
    int const heavy = __LINE__ + 2;
    game::Subs subs; // as nearly all of game/ does it
    subs.add(signal, [&] { spend(20); });
    Scheduler scheduler;
    scheduler.run([&] { spend(10); });
    int const outer = __LINE__ + 1;
    scheduler.run([&] {
        spend(5);
        signal.emit();
    });

    work::reset();
    scheduler.tick();
    auto const& summary = work::sinceReset();
    CHECK_EQ(summary.ms, 400.0);
    CHECK_EQ(summary.longest.ms, 300.0);
    CHECK_EQ(work::name(summary.longest.place), "tests/test_hitches.cpp:" + std::to_string(outer));
    CHECK_EQ(summary.inner.ms, 200.0);
    CHECK_EQ(work::name(summary.inner.place), "tests/test_hitches.cpp:" + std::to_string(heavy));

    work::reset();
    scheduler.run([&] { spend(10); });
    scheduler.tick();
    CHECK_EQ(work::sinceReset().longest.ms, 100.0);
    CHECK_EQ(work::sinceReset().inner.ms, 0.0); // nothing inside it
}

TEST("hitches: the line in the log") {
    Hitch hitch{Kind::Slow, 0, 110.44, 110.2, {105.9, {work::Place::current(), 105.4}, {}}, {true, "bombplant.buying", 1, 9}};
    auto  text = toLogText({hitch, 0});
    CHECK(text.starts_with("Hitch: 110.4 ms, level tick 110.2, plugin 105.9 (longest tests/test_hitches.cpp:"));
    CHECK(text.ends_with(" 105.4); match bombplant.buying, 1 players, 9 bots"));
    CHECK(toLogText({hitch, 3}).ends_with("; 3 smaller ones since the last line"));
    CHECK(toLogText({hitch, 0, 940}).ends_with(" 9 bots; 0.9 s ago")); // held back by the limit

    Hitch late{Kind::LateTick, 0, 152, 6, {}, {false, "bombplant.idle", 1, 0}};
    CHECK_EQ(
        toLogText({late, 0}),
        "Hitch: 152.0 ms from one tick to the next, the main loop took 6.0 of them; no match bombplant.idle, 1 players, 0 bots"
    );
}

TEST("hitches: the command") {
    fake::reset();
    CHECK(contains(game::HitchCommand::listHitches().message, "最近 20 秒伺服器沒有停頓"));

    // `at`: ms ago
    fake::world().hitches = {{Kind::Slow, 12'300, 110.4, 110, {105.9, {work::Place::current(), 105.4}, {}}, {true, "bombplant.buying"}}};
    auto text = game::HitchCommand::listHitches().message;
    CHECK(contains(text, "停頓 1 次"));
    CHECK(contains(text, "12.3 秒前停了 110.4 毫秒，插件用了 105.9 毫秒"));
    CHECK(contains(text, "test_hitches.cpp:"));

    // too many for the chat: the longest ten, still in the order of time
    fake::world().hitches.clear();
    for (int i = 0; i < 30; ++i) fake::world().hitches.push_back({Kind::Slow, 19'000.0 - i * 100, i < 15 ? 60.0 + i : 30.0});
    text = game::HitchCommand::listHitches().message;
    CHECK(contains(text, "停頓 30 次，最嚴重的 10 次"));
    CHECK_EQ(std::ranges::count(text, '\n'), 10);
    CHECK(!contains(text, " 64.0 ") && contains(text, " 65.0 ") && contains(text, " 74.0 "));
    CHECK(text.find(" 65.0 ") < text.find(" 74.0 "));
}
