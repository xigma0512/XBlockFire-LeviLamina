#pragma once

namespace xbf::game::PlayerPush {

// Players who overlap push each other apart, as in Java Edition: walking through somebody works, against resistance.
// Bedrock does this for mobs only, `minecraft:pushable` in player.json does not change that (docs/TECHNICAL.md).
// Everybody pushes everybody, in the lobby too; not those who watch. Strength: match.json, playerPush.
void init();
void shutdown();

} // namespace xbf::game::PlayerPush
