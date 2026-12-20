#pragma once

namespace xbf::game {

// modules/player/PlayerDeathHandler.ts: kill attribution (entityHurt + entityDie) and the `playerDied` game event consumer.
namespace PlayerDeathHandler {

// Subscribes events::actorHurt / events::playerDie and gameEvents::playerDied.
void init();
void shutdown();

} // namespace PlayerDeathHandler

} // namespace xbf::game
