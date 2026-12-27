#pragma once

#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec3.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class Player;

namespace xbf {

// ---- text -----------------------------------------------------------------
void sendMessage(Player& player, std::string const& text);
void setActionBar(Player& player, std::string const& text);
// Sends title + subtitle with explicit times (ticks). Mirrors onScreenDisplay.setTitle(title, {subtitle, fadeIn, stay, fadeOut}).
void setTitle(Player& player, std::string const& title, std::string const& subtitle, int fadeIn, int stay, int fadeOut);
// Changes the subtitle of the title that is on the screen; without a title nothing is seen. There is no counterpart for the
// title: a new one without a subtitle takes the old subtitle away.
void setSubtitle(Player& player, std::string const& subtitle);

// Text of the boss bar, which the resource pack draws as the kill feed at the top right (no bar). Empty = hidden.
void setBossBarText(Player& player, std::string const& text);
// In characters, not bytes, format codes included. The client leaves the server when the text is longer (disconnect reason
// 122), and the server does not check it.
inline constexpr std::size_t BOSS_BAR_TEXT_MAX = 256;
// Changes the text of a bar that is there already; nothing happens when it is not.
void changeBossBarText(Player& player, std::string const& text);

// The list of the scoreboard on this player's client alone, which the resource pack draws on the pause screen: the first row
// on top, no length limit in the protocol. No rows = no list. The client keeps the first text it gets for an id.
struct ListRow {
    std::int64_t id;
    std::string  text;
};
void setPlayerList(Player& player, std::vector<ListRow> const& rows);

// Molang query.variant of the target on this viewer's client alone, for the resource pack; 0 for everybody else. The client
// forgets it when the target comes into view again: repeat it now and then.
void setVariantFor(Player& viewer, Player& target, int variant);

// ---- sound ----------------------------------------------------------------
struct SoundOptions {
    float               volume = 1.0f;
    float               pitch  = 1.0f;
    std::optional<Vec3> location; // empty = at the player's own position (2D-ish)
};
// player.playSound(id, options)
void playSound(Player& player, std::string const& id, SoundOptions const& options = {});
// dimension.playSound(id, location, {volume, pitch}) -> every player in that dimension
// The same sound for every player of the list (encoded once).
void playSoundFor(std::vector<Player*> const& players, std::string const& id, Vec3 const& location, float volume = 1.0f, float pitch = 1.0f);
void playSoundAt(int dimId, std::string const& id, Vec3 const& location, float volume = 1.0f, float pitch = 1.0f);
// player.stopSound(id)
void stopSound(Player& player, std::string const& id);

// ---- particles ------------------------------------------------------------
using MolangFloats = std::vector<std::pair<std::string, float>>; // e.g. {"variable.width", 0.2f}
// dimension.spawnParticle(id, pos) -> every player in that dimension
void spawnParticle(int dimId, std::string const& id, Vec3 const& pos, MolangFloats const& vars = {});
// player.spawnParticle(id, pos) -> only these players (one packet object for all: variables are slow to encode)
void spawnParticleFor(std::vector<Player*> const& players, std::string const& id, Vec3 const& pos, MolangFloats const& vars = {});

// player.onScreenDisplay / @minecraft/server-ui uiManager.closeAllForms(player): closes any open form on the client.
void closeAllForms(Player& player);

// ---- camera / client ------------------------------------------------------
// camerashake add <player> <intensity> <seconds> rotational|positional
void cameraShake(Player& player, float intensity, float seconds, bool rotational = true);
// camera <player> fade time <in> <hold> <out> color r g b  (seconds, colour 0..1)
// Nothing ends a fade early, not even `camera clear`. Another one in the meantime is merged with it: the screen fills again,
// in the colour of the first one, and it is over when the later one is. At least 0.5 seconds in all.
void cameraFade(Player& player, float fadeIn, float hold, float fadeOut, float r, float g, float b);
// camera <player> fov_set <degrees> <seconds> linear | camera <player> fov_clear
void cameraFov(Player& player, float degrees, float easeTime);
void clearCameraFov(Player& player);
// camera <player> set <preset>
void setCameraPreset(Player& player, std::string const& preset);
// Moves the player's own client there at once, without the server knowing: only for the steps between two teleports.
// `pos` = the feet.
void movePlayerView(Player& player, Vec3 const& pos, Vec2 const& rot);
// Whether this player sees the target's body and name. Hidden only until the client gets the entity anew (it came into
// range).
void setBodyShown(Player& viewer, Player& target, bool shown);
// hud <player> hide <element> for each element (armor, air_bubbles, status_effects, hunger, item_text, ...)
void hideHudElements(Player& player, std::vector<std::string> const& elements);
// hud <player> reset <element>
void showHudElement(Player& player, std::string const& element);

} // namespace xbf
