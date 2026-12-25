#pragma once

namespace xbf::game::PlayerPush {

// Players who overlap push each other apart, as in Java Edition: who walks into somebody shoves them along.
// Bedrock does this for mobs only, `minecraft:pushable` in player.json does not change that (docs/TECHNICAL.md).
// Everybody pushes everybody, in the lobby too; not those who watch. Strength: match.json, playerPush.
void init();
void shutdown();

} // namespace xbf::game::PlayerPush
