#include "xbf/game/ui/hud/components/DebugInfo.h"

#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/settings/Config.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Performance.h"

#include <cstdint>
#include <cstdio>

namespace xbf::game::DebugInfo {

namespace {
std::string toFixed(double v, int digits) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", digits, v);
    return buf;
}
} // namespace

std::vector<std::string> format() {
    if (!Config::game::DEBUG) return {};

    // Once a second: every change replaces a sidebar line for all players.
    static std::string   line;
    static std::uint64_t updatedAt = 0;
    auto                 now       = scheduler().currentTick();
    if (line.empty() || now >= updatedAt + 20) {
        updatedAt = now;
        line      = cat(
            FC::Gray, "TPS: ", FC::Green, toFixed(Performance::tps(), 1), " ",
            FC::Gray, "MSPT: ", FC::Yellow, toFixed(Performance::mspt(), 1), " ",
            FC::Gray, "Hz: ", FC::Aqua, toFixed(preciseClock::rate(), 0) // weapon clock
        );
    }
    return {"", line}; // spacer first
}

} // namespace xbf::game::DebugInfo
