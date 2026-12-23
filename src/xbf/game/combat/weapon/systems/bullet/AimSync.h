#pragma once

#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

#include <functional>

// Where a shot goes. Clients tell where they look only once per tick (PlayerAuthInputPacket), and the direction the server
// has applied to the player is older than that: a shot fired with it flies into the middle of a flick.
//  - Trigger: its packet has no direction in it. The server holds it back until the next input arrives and handles it a few
//    ms later, but before it applies that input. The direction of the shot is the one in that input.
//  - Weapon clock (automatic fire, bursts): these shots fall between two inputs. The bullet waits for the second one and
//    takes the direction in between; sound and recoil do not wait.
namespace xbf::game::AimSync {

void init();
void shutdown();

// `waitedMs`: how long ago the shot was fired.
using Shot = std::function<void(Player& shooter, Vec3 const& view, double waitedMs)>;

// Calls `shot` once the direction is known: at once, or with the next input (100 ms at most). Not at all when the player leaves before that.
// `trigger`: fired by a packet of the player; otherwise by the weapon clock (automatic fire, bursts).
void aim(Player& shooter, bool trigger, Shot shot);

} // namespace xbf::game::AimSync
