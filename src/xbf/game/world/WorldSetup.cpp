#include "xbf/game/world/WorldSetup.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::WorldSetup {

namespace {
Subs gSubs;

// No name above anybody's head, also in the lobby (the health bars of the teammates are OverheadTags'). The server's name
// tag is empty, so every client gets it that way. Commands and the plugin know the players by their real name, not by this.
void hideName(Player& player) {
    if (!nameTagOf(player).empty()) setNameTag(player, "");
}
}

void init() {
    gSubs.add(events::worldLoad(), [] {
        // The dead go on as spectators, with the picture of a teammate or towards their respawn.
        setImmediateRespawn(true);
        // The maps do not change by themselves (grass, copper, crops, vines).
        setGameRule("randomtickspeed", "0");
        // Nor by a grenade: one that comes to rest on a decorated pot could break it.
        setGameRule("projectilescanbreakblocks", "false");
    });
    // Every tick: also those whose client is still loading, and whatever gives the name back.
    gSubs.add(events::tick(), [] {
        for (auto* player : allPlayers()) hideName(*player);
    });
    gSubs.add(events::playerLeave(), [](Player& player) { setNameTag(player, nameOf(player)); });
    gSubs.add(events::playerJoin(), [](Player& player) {
        hideHudElements(player, {"armor", "air_bubbles", "status_effects", "hunger", "item_text"});
        setCameraPreset(player, "minecraft:first_person");
        hideName(player);
    });
}

void shutdown() {
    gSubs.clear();
    for (auto* player : allPlayers()) setNameTag(*player, nameOf(*player));
}

} // namespace xbf::game::WorldSetup
