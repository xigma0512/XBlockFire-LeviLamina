#pragma once

namespace xbf::game::PlayerEntry {

// Players come and go: takes them into the room (MemberManager), tells the others, and puts them where they belong, into
// the lobby or to the spectators of the running match.
// Subscribes worldLoad / playerJoin / playerLeave.
void init();
// Also empties the room.
void shutdown();

} // namespace xbf::game::PlayerEntry
