#include "xbf/game/world/WorldSetup.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::WorldSetup {

namespace {
Subs gSubs;
}

void init() {
    gSubs.add(events::playerJoin(), [](Player& player) {
        hideHudElements(player, {"armor", "air_bubbles", "status_effects", "hunger", "item_text"});
        setCameraPreset(player, "minecraft:first_person");

        PlayerId id = idOf(player);
        scheduler().runTimeout(
            [id] {
                // PORT-FIX: the player may have left during the 10 s delay.
                auto* p = findPlayer(id);
                if (!p) return;
                sendMessage(*p, cat(FC::Yellow, L::translate("prestart.suggest_settings")));
                sendMessage(*p, L::translate("prestart.camera_shake", FC::Green));
                sendMessage(*p, L::translate("prestart.fov_adjust", FC::Red));
                Sound::playTo("note.bell", *p);
            },
            200
        );
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::WorldSetup
