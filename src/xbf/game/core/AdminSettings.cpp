#include "xbf/game/core/AdminSettings.h"

#include "xbf/game/core/Room.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/io/Logger.h"

#include <algorithm>

namespace xbf::game::AdminSettings {

bool countsNow() {
    return std::ranges::all_of(Rooms::all(), [](Room* room) {
        return room->phases().inLobby() && !room->phases().isPhaseTransitioning();
    });
}

Result change(Player& admin, std::function<void(MatchSettings::Config&)> const& edit) {
    if (!isOperator(admin)) return {false, L::translate("menu.no_permission")};

    auto config = MatchSettings::get();
    edit(config);
    auto change = MatchSettings::set(std::move(config));
    xbf::logger().info("match.json: changed by {}", nameOf(admin));

    Result result{true, L::translate(countsNow() ? "setting.saved.now" : "setting.saved.next_match")};
    for (auto const& [field, from, to] : change.corrections)
        result.notes.push_back(L::translate("setting.corrected", L::translate("setting." + field), from, to));
    if (!change.written) result.notes.push_back(L::translate("setting.not_written"));
    return result;
}

void toggleMap(MatchSettings::Config& config, int mapId) {
    if (std::erase(config.mapRotation, mapId) == 0) config.mapRotation.push_back(mapId);
}

} // namespace xbf::game::AdminSettings
