#include "xbf/game/command/handlers/DebugRecoil.h"

#include "xbf/game/util/Lang.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"

#include <string>

namespace xbf::game::DebugRecoilCommand {

CommandResult use(std::optional<Recoil::Mode> mode, int viewDelayMs) {
    if (mode) Recoil::setMode(*mode, viewDelayMs);
    std::string name = Recoil::toString(Recoil::mode());
    auto        text = L::translate("debug.recoil", name, L::translate("debug.recoil." + name));
    if (int delay = Recoil::viewDelayMs(); delay > 0) text += L::translate("debug.recoil.delay", delay);
    return CommandResult::ok(text);
}

} // namespace xbf::game::DebugRecoilCommand

// ---- command registration -------------------------------------------------------------------------------------
namespace xbf::game::DebugRecoilCommand {
enum class DebugRecoilParam { climb, view, step }; // the order of Recoil::Mode
} // namespace xbf::game::DebugRecoilCommand

template <>
struct ll::command::enum_name<xbf::game::DebugRecoilCommand::DebugRecoilParam> {
    static constexpr char const* value = "xblockfire:enum.debug_recoil";
};

namespace xbf::game::DebugRecoilCommand {

// Command parameter structs need linkage (boost::pfr reflection): keep them out of the anonymous namespace.
struct DebugRecoilModeParam {
    DebugRecoilParam mode;
    int              delay = 0;
};

void registerCommands() {
    auto& cmd = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "xblockfire:debug.recoil",
        "[管理員] 切換後座力模式（全伺服器）",
        CommandPermissionLevel::GameDirectors,
        CommandFlagValue::None
    );
    cmd.overload().execute([](CommandOrigin const&, CommandOutput& output) { report(output, use(std::nullopt)); });
    cmd.overload<DebugRecoilModeParam>().required("mode").optional("delay").execute(
        [](CommandOrigin const&, CommandOutput& output, DebugRecoilModeParam const& p) {
            report(output, use((Recoil::Mode)p.mode, p.delay));
        }
    );
}

} // namespace xbf::game::DebugRecoilCommand
