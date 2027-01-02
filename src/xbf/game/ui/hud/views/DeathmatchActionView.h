#pragma once

namespace xbf::game {
class Room;
}

namespace xbf::game::DeathmatchActionView {

// Deathmatch HUD, from the preparation to the end of the match. Once per phase tick.
void update(Room& room);

} // namespace xbf::game::DeathmatchActionView
