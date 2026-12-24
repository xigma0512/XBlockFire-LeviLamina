// Logic that needs nothing of the world.

#include "check.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/ui/hud/components/TopBar.h"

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
    CHECK_EQ(EquipmentPointManager::getPointLimit(0, 0), 10);
    CHECK_EQ(EquipmentPointManager::getPointLimit(1, 0), 20);
    CHECK_EQ(EquipmentPointManager::getPointLimit(1, 1), 33);
    CHECK_EQ(EquipmentPointManager::getPointLimit(3, 0), 40);
    CHECK_EQ(EquipmentPointManager::getPointLimit(3, 1), 10);
    CHECK_EQ(EquipmentPointManager::getPointLimit(4, 4), 40);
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
