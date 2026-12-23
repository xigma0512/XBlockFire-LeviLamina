#pragma once

#include "xbf/api/Server.h"

#include <string>

namespace xbf::game {

// tabId: 'team' | 'map' | 'mode', for admins also 'admin' | 'bot' | 'debug' (lobby only).
namespace LobbyMenu {

void open(Player& player, std::string const& tabId = "team");

} // namespace LobbyMenu

} // namespace xbf::game
