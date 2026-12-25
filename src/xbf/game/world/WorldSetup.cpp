#include "xbf/game/world/WorldSetup.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::WorldSetup {

namespace {
Subs gSubs;
}

void init() {
    // The dead go on as spectators, with the picture of a teammate or towards their respawn.
    gSubs.add(events::worldLoad(), [] { setImmediateRespawn(true); });
    gSubs.add(events::playerJoin(), [](Player& player) {
        hideHudElements(player, {"armor", "air_bubbles", "status_effects", "hunger", "item_text"});
        setCameraPreset(player, "minecraft:first_person");
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::WorldSetup
