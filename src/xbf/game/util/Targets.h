#pragma once

#include "xbf/api/Server.h"

#include <vector>

namespace xbf::game {

// Who gets a message or sound. There is no "everybody": the rooms do not hear each other.
// Holds raw Player pointers: only valid for the duration of the call it is passed to.
class Targets {
public:
    Targets(Player& player) : mPlayers{&player} {}
    Targets(Player* player) {
        if (player) mPlayers.push_back(player);
    }
    Targets(std::vector<Player*> players) : mPlayers(std::move(players)) {}

    [[nodiscard]] std::vector<Player*> resolve() const { return mPlayers; }

private:
    std::vector<Player*> mPlayers;
};

} // namespace xbf::game
