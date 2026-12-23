#pragma once

#include "xbf/game/util/FormatCode.h"

#include "mc/server/commands/CommandOutput.h"

#include <optional>
#include <string>

namespace xbf::game {

// What a command handler answers. The lobby menu uses the same handlers.
struct CommandResult {
    std::string message;
    bool        success = true;

    static CommandResult ok(std::string const& text) { return {cat(FC::Gray, ">> ", FC::Yellow, text)}; }
    static CommandResult fail(std::string const& text) { return {cat(FC::Gray, ">> ", FC::Red, text), false}; }
};

// nullopt = no output.
inline void report(CommandOutput& output, std::optional<CommandResult> const& result) {
    if (!result) return;
    if (result->success) output.success(result->message);
    else output.error(result->message);
}

} // namespace xbf::game
