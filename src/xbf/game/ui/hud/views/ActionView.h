#pragma once

namespace xbf::game {
class Room;
}

namespace xbf::game::ActionView {

// BombPlant action / buying / round-end HUD. Once per phase tick.
void update(Room& room);

} // namespace xbf::game::ActionView
