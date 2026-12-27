#pragma once

class Actor;
class Player;

// Picking up what lies on the ground by walking into it.
namespace xbf::game::TouchPickup {

// A living player of one of the two teams. Not a bot: one goes and clicks on what it wants (BotBrain), and must not catch
// what is meant for a person because it happens to stand there.
bool isAble(Player& player);

// The boxes of the two overlap. No margin: whatever is between them, a wall or a floor, keeps them apart.
bool touches(Player& player, Actor& thing);

} // namespace xbf::game::TouchPickup
