#include "xbf/game/command/handlers/LagTest.h"

#include "xbf/game/combat/weapon/systems/bullet/LagCalibration.h"
#include "xbf/game/util/FormatCode.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

namespace xbf::game::LagTestCommand {

void registerCommands() {
    static bool registered = false;
    if (registered) return;
    registered = true;

    auto& cmd = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "xblockfire:lagtest",
        "[管理員] 測量畫面延遲，用於延遲補償；再輸入一次結束",
        CommandPermissionLevel::GameDirectors,
        CommandFlagValue::None
    );
    cmd.overload().execute([](CommandOrigin const& origin, CommandOutput& output) {
        Actor* entity = origin.getEntity();
        if (!entity || !entity->isPlayer()) return output.error("只有玩家可以使用");
        auto result = LagCalibration::toggle(static_cast<Player&>(*entity));
        if (result.ok) output.success(cat(FC::Gray, ">> ", FC::Yellow, result.text));
        else output.error(cat(FC::Gray, ">> ", FC::Red, result.text));
    });
}

} // namespace xbf::game::LagTestCommand
