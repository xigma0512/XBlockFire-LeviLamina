#pragma once

#include <optional>
#include <string>

namespace xbf::game::MapLoading {

// The players were just teleported to the map of a new match: the countdown waits until it has reached every client.
void start();

// Call once per tick before counting down. The text to show while somebody is still loading; nullopt = go on.
std::optional<std::string> waitingText();

} // namespace xbf::game::MapLoading
