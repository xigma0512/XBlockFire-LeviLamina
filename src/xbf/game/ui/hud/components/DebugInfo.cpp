#include "xbf/game/ui/hud/components/DebugInfo.h"

#include "xbf/game/settings/Config.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Performance.h"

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

    auto tps  = toFixed(Performance::tps(), 1);
    auto mspt = toFixed(Performance::mspt(), 1);

    return {
        "", // Spacer
        cat(FC::Gray, "TPS: ", FC::Green, tps, " ", FC::Gray, "MSPT: ", FC::Yellow, mspt),
    };
}

} // namespace xbf::game::DebugInfo
