#include "xbf/game/combat/weapon/systems/gun/Recoil.h"

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"

#include "ll/api/io/Logger.h"

namespace xbf::game::Recoil {

namespace {
Mode gMode = Mode::Fan;
} // namespace

void init() {
    auto const& name = WeaponSettings::get().recoilMode;
    auto        mode = parse(name);
    if (!mode) xbf::logger().warn("weapon.json: recoilMode: there is no \"{}\", using \"fan\"", name);
    setMode(mode.value_or(Mode::Fan));
    xbf::logger().info("Recoil: mode={}", toString(gMode));
}

Mode mode() { return gMode; }

void setMode(Mode mode) { gMode = mode; }

char const* toString(Mode mode) { return mode == Mode::Fan ? "fan" : "step"; }

std::optional<Mode> parse(std::string const& name) {
    for (auto mode : {Mode::Fan, Mode::Step})
        if (name == toString(mode)) return mode;
    return std::nullopt;
}

bool fans(GunActor const& gun) { return gun.config.sprayFan && gMode == Mode::Fan; }

} // namespace xbf::game::Recoil
