#include "xbf/game/command/CommandRegistry.h"

#include "xbf/game/command/handlers/Bots.h"
#include "xbf/game/command/handlers/DebugWeapons.h"
#include "xbf/game/command/handlers/Rooms.h"

namespace xbf::game::BossTextProbe { void registerCommands(); } // TEMPORARY

namespace xbf::game::CommandRegistry {

void init() {
    RoomCommand::registerCommands();
    BotCommand::registerCommands();
    DebugWeaponCommand::registerCommands();
    BossTextProbe::registerCommands(); // TEMPORARY
}

// Commands owned by the mod are disabled by LeviLamina when the mod is disabled.
void shutdown() {}

} // namespace xbf::game::CommandRegistry
