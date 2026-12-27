#include "xbf/game/command/handlers/Hitches.h"

#include "xbf/api/Performance.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"

#include <algorithm>
#include <format>
#include <functional>

namespace xbf::game::HitchCommand {

namespace {
constexpr size_t MAX_LISTED = 10; // a slow server has hundreds

std::string tenths(double value) { return std::format("{:.1f}", value); }

std::string describe(work::Part const& part) { return cat(FC::Aqua, work::name(part.place), FC::Gray, " ", tenths(part.ms)); }
} // namespace

CommandResult listHitches() {
    int const seconds = (int)(HitchLog::KEPT_MS / 1000);
    auto      hitches = Performance::recentHitches();
    if (hitches.empty()) return CommandResult::ok(L::translate("hitch.none", seconds));

    size_t const all  = hitches.size();
    std::string  text = L::translate("hitch.header", seconds, all);
    if (all > MAX_LISTED) {
        text = L::translate("hitch.longest_only", seconds, all, MAX_LISTED);
        std::ranges::sort(hitches, std::greater{}, &Hitch::lost);
        hitches.resize(MAX_LISTED);
        std::ranges::sort(hitches, std::greater{}, &Hitch::at); // the oldest first again
    }
    for (auto const& hitch : hitches) {
        bool late = hitch.kind == Hitch::Kind::LateTick;
        text      += "\n" + cat(FC::White, " - ");
        text      += L::translate(
            late ? "hitch.late" : "hitch.slow",
            tenths(hitch.at / 1000),
            tenths(hitch.ms),
            tenths(late ? hitch.busyMs : hitch.plugin.ms)
        );
        if (hitch.plugin.longest.ms > 0) text += " " + describe(hitch.plugin.longest);
        if (hitch.plugin.inner.ms > 0) text += " > " + describe(hitch.plugin.inner);
        text += cat(FC::Gray, " [", hitch.scene.phase, "]");
    }
    return CommandResult::ok(text);
}

void registerCommands() {
    auto& cmd = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "xblockfire:debug.hitches",
        "[管理員] 列出伺服器最近 20 秒的停頓",
        CommandPermissionLevel::GameDirectors,
        CommandFlagValue::None
    );
    cmd.overload().execute([](CommandOrigin const&, CommandOutput& output) { report(output, listHitches()); });
}

} // namespace xbf::game::HitchCommand
