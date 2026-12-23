#pragma once

class Player;

namespace xbf::game::ItemRaise {

// Grenades, the knife and the C4 can only be used 0.4 s after they were taken in hand, like guns (whose time is
// per gun, see GunRaiseSystem). The state is also the player's synced "player:item_raised" property: the behavior
// pack's grenade controllers and the resource pack's knife swing wait for it.
void init();
void shutdown();

// The item in the selected slot was replaced by another one without a slot change.
void itemChanged(Player& player);

// True also for items without a raise time.
bool isRaised(Player& player);

} // namespace xbf::game::ItemRaise
