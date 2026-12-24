#pragma once

namespace xbf::game::MatchSettings {

// config/match.json
struct Config {
    int version = 1;
    // The countdown in the lobby runs while there are this many players: everybody but those who chose to spectate.
    int autoStartPlayers = 10;
};

void          load();
Config const& get();

} // namespace xbf::game::MatchSettings
