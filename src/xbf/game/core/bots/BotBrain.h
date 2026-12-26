#pragma once

namespace xbf::game::BotBrain {

// Lets the test bots (BotManager) play: they buy a gun, walk, shoot, plant and defuse. An admin can switch it off: then they
// stand where they are, to test things on them. Only what a player can do too; the way they do it is in BotWalk and BotFight.

void init();
void shutdown();

// Until the plugin is disabled, also for bots that are added later.
void setActive(bool active);
bool isActive();

} // namespace xbf::game::BotBrain
