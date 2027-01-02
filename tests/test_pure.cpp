// Logic that needs nothing of the world.

#include "GameTest.h"
#include "check.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/ui/hud/components/TopBar.h"

#include <algorithm>
#include <set>
#include <utility>
#include <vector>

using namespace xbf;
using namespace xbf::game;

TEST("scheduler: runTimeout runs once, after the given ticks") {
    Scheduler scheduler;
    int       runs = 0;
    scheduler.runTimeout([&] { ++runs; }, 3);
    for (int i = 0; i < 2; ++i) scheduler.tick();
    CHECK_EQ(runs, 0);
    for (int i = 0; i < 10; ++i) scheduler.tick();
    CHECK_EQ(runs, 1);
}

TEST("scheduler: an interval can cancel itself") {
    Scheduler scheduler;
    int       runs = 0;
    TaskId    id   = kNoTask;
    id = scheduler.runInterval(
        [&] {
            if (++runs == 2) scheduler.clearRun(id);
        },
        3
    );
    for (int i = 0; i < 20; ++i) scheduler.tick();
    CHECK_EQ(runs, 2);
}

TEST("scheduler: a task can cancel another one that is due in the same tick") {
    Scheduler scheduler;
    int       runs   = 0;
    TaskId    second = kNoTask;
    scheduler.run([&] { scheduler.clearRun(second); });
    second = scheduler.run([&] { ++runs; });
    scheduler.tick();
    scheduler.tick();
    CHECK_EQ(runs, 0);
}

TEST("equipment points start over after the sides are switched") {
    CHECK_EQ(EquipmentPointManager::getPointLimit(0, 0), 8);
    CHECK_EQ(EquipmentPointManager::getPointLimit(1, 0), 20);
    CHECK_EQ(EquipmentPointManager::getPointLimit(1, 1), 33);
    CHECK_EQ(EquipmentPointManager::getPointLimit(3, 0), 35);
    CHECK_EQ(EquipmentPointManager::getPointLimit(3, 1), 8);
    for (auto [a, d] : {std::pair{4, 4}, {5, 4}, {4, 5}, {5, 5}, {9, 9}}) CHECK_EQ(EquipmentPointManager::getPointLimit(a, d), 35);
}

TEST("match rules: every score that a match can have") {
    using enum TeamEnum;
    int                           ended = 0;
    std::set<std::pair<int, int>> seen;
    // All matches, round by round. As the score is seen before the sides change.
    std::vector<std::pair<int, int>> open{{0, 0}};
    while (!open.empty()) {
        auto [a, d] = open.back();
        open.pop_back();
        if (!seen.insert({a, d}).second) continue;
        bool overtime = a >= 4 && d >= 4;
        CHECK_EQ(MatchRules::isOvertime(a, d), overtime);
        CHECK_EQ(MatchRules::isFirstRound(a, d), a + d == 0 || a + d == 4 || (a == 4 && d == 4));
        if (auto winner = MatchRules::winner(a, d)) {
            ++ended;
            CHECK(winner == (a > d ? Attacker : Defender));
            int best = std::max(a, d), other = std::min(a, d);
            CHECK(best == 5 ? other <= 3 : best == 10 ? other == 8 || other == 9 : best > 5 && other == best - 2);
            continue;
        }
        CHECK_EQ(MatchRules::switchesSides(a, d), a + d == 4 || overtime);
        CHECK(a < 10 && d < 10);
        open.push_back({a + 1, d});
        open.push_back({a, d + 1});
    }
    CHECK_EQ(ended, 2 * (4 + 5 + 1)); // 5:0-5:3, 6:4-10:8, 10:9
}

TEST("top bar: time formats") {
    CHECK_EQ(TopBar::formatTime(105 * 20, false), "01:45");
    CHECK_EQ(TopBar::formatTime(0, false), "00:00");
    CHECK_EQ(TopBar::formatTime(197, true), "09.85");
}

TEST("every gun in the shop has its own config") {
    int guns = 0;
    for (auto const& product : shopCatalog()) {
        if (!product.isGun()) continue;
        ++guns;
        CHECK_EQ(gunConfig(product.productId).id, product.productId); // unknown ids silently get the Glock 17
    }
    CHECK_EQ(guns, 14);
}
