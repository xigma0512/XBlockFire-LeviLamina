#pragma once

#include <vector>

namespace xbf::game::MatchSettings {

// config/match.json
struct Config {
    int version = 1;
    // The countdown in the lobby runs while there are this many players: everybody but those who chose to spectate.
    int autoStartPlayers = 10;
    // Map ids: after every match the next one, over and over. Empty = the map stays.
    std::vector<int> mapRotation = {0, 2, 3, 4};
};

void          load();
Config const& get();

} // namespace xbf::game::MatchSettings
