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
    // How strongly players who overlap push each other apart. 0.05 = Java Edition, 0 = not at all.
    float playerPush = 0.05f;
};

void          load();
Config const& get();

} // namespace xbf::game::MatchSettings
