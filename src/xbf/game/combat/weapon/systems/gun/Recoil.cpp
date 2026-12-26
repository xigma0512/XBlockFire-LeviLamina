#include "xbf/game/combat/weapon/systems/gun/Recoil.h"

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"

#include "ll/api/io/Logger.h"

#include <algorithm>

namespace xbf::game::Recoil {

namespace {
constexpr int MOST_DELAY_MS = 500;

Mode gMode        = Mode::Climb;
int  gViewDelayMs = 0;
} // namespace

void init() {
    auto const& name = WeaponSettings::get().recoilMode;
    auto        mode = parse(name);
    if (!mode) xbf::logger().warn("weapon.json: recoilMode: there is no \"{}\", using \"climb\"", name);
    setMode(mode.value_or(Mode::Climb));
    xbf::logger().info("Recoil: mode={}", toString(gMode));
}

Mode mode() { return gMode; }

void setMode(Mode mode, int viewDelayMs) {
    gMode        = mode;
    gViewDelayMs = mode == Mode::View ? std::clamp(viewDelayMs, 0, MOST_DELAY_MS) : 0;
}

int viewDelayMs() { return gViewDelayMs; }

char const* toString(Mode mode) {
    switch (mode) {
    case Mode::View: return "view";
    case Mode::Step: return "step";
    default: return "climb";
    }
}

std::optional<Mode> parse(std::string const& name) {
    for (auto mode : {Mode::Climb, Mode::View, Mode::Step})
        if (name == toString(mode)) return mode;
    return std::nullopt;
}

bool climbs(GunActor const& gun) { return gun.config.climbing && gMode != Mode::Step; }

} // namespace xbf::game::Recoil
