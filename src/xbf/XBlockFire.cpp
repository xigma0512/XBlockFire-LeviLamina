#include "xbf/XBlockFire.h"

#include "xbf/api/Events.h"
#include "xbf/api/Forms.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/Game.h"

#include "ll/api/mod/RegisterHelper.h"

namespace xbf {

XBlockFire& XBlockFire::getInstance() {
    static XBlockFire instance;
    return instance;
}

bool XBlockFire::load() {
    getSelf().getLogger().info("Loading XBlockFire...");
    return true;
}

bool XBlockFire::enable() {
    events::install();
    prepareForms();
    game::init();
    // Script `worldLoad` equivalent: the first server tick after enabling.
    Scheduler::get().run([] { events::worldLoad().emit(); });
    getSelf().getLogger().info("XBlockFire enabled");
    return true;
}

bool XBlockFire::disable() {
    events::runOnTickThread([] {
        game::shutdown();
        preciseClock::setFine(false); // gives the 1 ms Windows timer back
        events::stopTicking();
    });
    events::uninstall();
    return true;
}

} // namespace xbf

LL_REGISTER_MOD(xbf::XBlockFire, xbf::XBlockFire::getInstance());
