#pragma once

namespace xbf::game::BlockLock {

// During a match nobody (admins included) uses a block: no doors, buttons or containers. A click on one belongs to the
// weapon in the hand, and nothing can be hidden from the round reset. In the lobby everything works.
void init();
void shutdown();

} // namespace xbf::game::BlockLock
