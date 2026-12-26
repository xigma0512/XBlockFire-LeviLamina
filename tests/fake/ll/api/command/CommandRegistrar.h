#pragma once

// Found before the one of LeviLamina: the handlers of the commands are tested, not how they are registered.

#include "ll/api/command/EnumName.h"

#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandPermissionLevel.h"

#include <string>

namespace ll::command {

struct Overload {
    Overload& required(char const*) { return *this; }
    Overload& optional(char const*) { return *this; }
    template <class F>
    void execute(F&&) {}
};

struct CommandHandle {
    template <class Param = void>
    Overload overload() {
        return {};
    }
};

struct CommandRegistrar {
    static CommandRegistrar& getInstance(bool) {
        static CommandRegistrar instance;
        return instance;
    }
    CommandHandle& getOrCreateCommand(std::string const&, std::string const&, CommandPermissionLevel, CommandFlag) {
        static CommandHandle handle;
        return handle;
    }
};

} // namespace ll::command
