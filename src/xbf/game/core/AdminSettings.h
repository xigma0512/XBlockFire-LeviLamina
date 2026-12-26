#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/settings/MatchSettings.h"

#include <functional>
#include <string>
#include <vector>

// The settings of match.json, changed by an admin in the game.
namespace xbf::game::AdminSettings {

struct Result {
    bool                     ok; // false = nothing was changed
    std::string              text;
    std::vector<std::string> notes; // what turned out differently from what the admin wanted
};

// Checks the permission, corrects the values and saves them. A running match goes on by the old rules.
Result change(Player& admin, std::function<void(MatchSettings::Config&)> const& edit);

// The change would count at once.
bool countsNow();

// A map that is in the rotation is taken out, another one becomes its last.
void toggleMap(MatchSettings::Config& config, int mapId);

} // namespace xbf::game::AdminSettings
