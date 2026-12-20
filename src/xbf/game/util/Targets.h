#pragma once

#include "xbf/api/Server.h"

#include <vector>

namespace xbf::game {

// Script `Player | Player[] | undefined` message/sound target.
// Default-constructed = every online player (the `undefined` case).
// Holds raw Player pointers: only valid for the duration of the call it is passed to.
class Targets {
public:
    Targets() = default;
    Targets(Player& player) : mAll(false), mPlayers{&player} {}
    Targets(Player* player) : mAll(false) {
        if (player) mPlayers.push_back(player);
    }
    Targets(std::vector<Player*> players) : mAll(false), mPlayers(std::move(players)) {}

    [[nodiscard]] std::vector<Player*> resolve() const { return mAll ? allPlayers() : mPlayers; }

private:
    bool                 mAll = true;
    std::vector<Player*> mPlayers;
};

} // namespace xbf::game
