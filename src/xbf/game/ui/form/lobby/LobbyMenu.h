#pragma once

#include "xbf/api/Server.h"

#include <string>

namespace xbf::game {

// ui/form/lobby/LobbyMenu.ts. tabId: 'team' | 'map' | 'mode' | 'admin'.
namespace LobbyMenu {

void open(Player& player, std::string const& tabId = "team");

} // namespace LobbyMenu

} // namespace xbf::game
