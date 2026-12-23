#pragma once

namespace xbf::game::ContainerLock {

// During a match nobody (admins included) opens containers: guns, throwables and the C4 could be hidden there from the
// round reset. Doors and buttons work as usual, and in the lobby everything does.
void init();
void shutdown();

} // namespace xbf::game::ContainerLock
