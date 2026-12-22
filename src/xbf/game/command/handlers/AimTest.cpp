#include "xbf/game/command/handlers/AimTest.h"

#include "xbf/game/combat/weapon/systems/bullet/AimSync.h"
#include "xbf/game/util/FormatCode.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

namespace xbf::game::AimTestCommand {
// Same order as AimSync::Mode.
enum class AimModeParam { old, latest, wait };
struct AimModeParams {
    AimModeParam mode;
};
} // namespace xbf::game::AimTestCommand

template <>
struct ll::command::enum_name<xbf::game::AimTestCommand::AimModeParam> {
    static constexpr char const* value = "xblockfire:enum.aim_mode";
};

namespace xbf::game::AimTestCommand {

void registerCommands() {
    static bool registered = false;
    if (registered) return;
    registered = true;

    auto& cmd = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "xblockfire:aimtest",
        "[管理員] 顯示每一槍的方向誤差（再輸入一次關閉），或切換彈道方向的取得方式",
        CommandPermissionLevel::GameDirectors,
        CommandFlagValue::None
    );
    cmd.overload().execute([](CommandOrigin const& origin, CommandOutput& output) {
        Actor* entity = origin.getEntity();
        if (!entity || !entity->isPlayer()) return output.error("只有玩家可以使用");
        bool on = AimSync::toggleTrace(static_cast<Player&>(*entity));
        output.success(cat(FC::Gray, ">> ", FC::Yellow, on ? "開始顯示每一槍的方向誤差" : "已停止顯示"));
    });
    cmd.overload<AimModeParams>().required("mode").execute(
        [](CommandOrigin const&, CommandOutput& output, AimModeParams const& p) {
            constexpr char const* kText[] = {"舊方法（伺服器目前的視角）", "最新收到的視角", "等待開槍後的視角"};
            AimSync::setMode(static_cast<AimSync::Mode>(p.mode));
            output.success(cat(FC::Gray, ">> ", FC::Yellow, "所有人的彈道方向改用：", kText[(int)p.mode]));
        }
    );
}

} // namespace xbf::game::AimTestCommand
