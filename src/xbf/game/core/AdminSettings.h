#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/settings/MatchSettings.h"

#include <cstddef>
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

// The limit of one round, on a page that shows `rounds` of them. A shorter list goes on with its last value, so the others
// keep theirs when one is changed.
int& pointLimit(MatchSettings::Config& config, std::size_t index, std::size_t rounds);

// A map that is in the rotation is taken out, another one becomes its last.
void toggleMap(MatchSettings::Config& config, int mapId);

} // namespace xbf::game::AdminSettings
