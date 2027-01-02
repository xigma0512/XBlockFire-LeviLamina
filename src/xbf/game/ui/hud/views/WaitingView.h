#pragma once

namespace xbf::game {
class Room;
}

namespace xbf::game::WaitingView {

// Lobby countdown HUD. Once per phase tick.
void update(Room& room);

} // namespace xbf::game::WaitingView
