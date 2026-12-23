#include "xbf/game/core/c4/states/Idle.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/states/Dropped.h"
#include "xbf/game/core/c4/states/Planting.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"

#include <cmath>

namespace xbf::game {

namespace {

constexpr const char* C4_ITEM_ID = "xblockfire:c4";

// All failures are shown as an actionbar message and return false.
bool canPlantC4(Player& source) {
    if (!MemberManager::isFighting(source) || MemberManager::getPlayerTeam(source) != TeamEnum::Attacker) {
        HudDriver::pushActionbar(source, cat(FC::Red, L::translate("c4.planting.not_attacker")), 40);
        return false;
    }

    int  dim = dimensionOf(source);
    Vec3 loc = location(source);

    bool isAtTarget = false;

    int  x  = (int)std::floor(loc.x);
    int  z  = (int)std::floor(loc.z);
    auto* bs = blockSource(dim);

    // Scans straight down the column from the player's feet (float start, y-- each step) to y = 0.
    if (bs) {
        for (double y = loc.y; y >= 0; y--) {
            if (bs->getBlock(BlockPos{x, (int)std::floor(y), z}).getTypeName() == "minecraft:redstone_block") {
                isAtTarget = true;
                break;
            }
        }
    }

    if (!isAtTarget) {
        HudDriver::pushActionbar(source, cat(FC::Red, L::translate("c4.planting.outside_range")), 40);
        return false;
    }

    if (!ItemRaise::isRaised(source)) {
        HudDriver::pushActionbar(source, cat(FC::Red, L::translate("c4.planting.not_raised")), 40);
        return false;
    }

    return true;
}

} // namespace

void C4IdleState::on_entry() {
    // Overworld only: every dropped_c4 / planted_c4 entity (BP family "c4").
    for (auto const* type : {"xblockfire:dropped_c4", "xblockfire:planted_c4"}) {
        for (auto* c4 : actorsOfType(0, type)) removeEntity(*c4);
    }

    mItemUseSub = events::itemUse().subscribe([](events::ItemUse& ev) {
        if (typeOf(ev.item) != C4_ITEM_ID) return;

        auto& source = ev.player;
        if (!MemberManager::includePlayer(source)) return;

        ev.cancel = !canPlantC4(source);
        if (!ev.cancel) {
            PlayerId id = idOf(source);
            scheduler().run([id] {
                // Released, killed or reset in the meantime: a planting state nobody ends would skip the checks above.
                auto* p = findPlayer(id);
                if (!p || C4Manager::getHandler().stateTag() != C4StateEnum::Idle
                    || typeOf(*p->mItemInUse->mItem) != C4_ITEM_ID)
                    return;
                C4Manager::updateState(std::make_unique<C4PlantingState>(id));
            });
        }
    });

    mActorSpawnSub = events::actorSpawn().subscribe([](Actor& entity) {
        if (!isValid(&entity)) return;

        auto const* item = droppedItemOf(entity);
        if (!item || typeOf(*item) != C4_ITEM_ID) return;

        Vec3 loc    = location(entity);
        Player* player = nullptr;
        for (auto* candidate : actorsNear(dimensionOf(entity), loc, 2, "minecraft:player")) {
            auto* p = asPlayer(candidate);
            if (p && MemberManager::includePlayer(*p)) {
                player = p;
                break;
            }
        }

        if (!player) {
            removeEntity(entity);
            xbf::logger().error(
                "C4 item entity spawned at {{{}, {}, {}}} but no owning player found in room ",
                loc.x,
                loc.y,
                loc.z
            );
            return;
        }

        C4Manager::updateState(std::make_unique<C4DroppedState>(loc));
        if (isValid(&entity)) removeEntity(entity);
    });
}

void C4IdleState::on_exit() {
    if (mItemUseSub) events::itemUse().unsubscribe(mItemUseSub);
    if (mActorSpawnSub) events::actorSpawn().unsubscribe(mActorSpawnSub);
    mItemUseSub = mActorSpawnSub = 0;
}

} // namespace xbf::game
