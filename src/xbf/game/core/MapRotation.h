#pragma once

namespace xbf::game {
class Room;
}

namespace xbf::game::MapRotation {

// After a match, once everybody is back in the lobby: the next map of match.json, which is announced. From a map that is
// not in the list to its first one.
void advance(Room& room);

} // namespace xbf::game::MapRotation
