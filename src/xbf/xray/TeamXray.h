#pragma once

#include <functional>
#include <string>

class Player;

namespace xbf::xray {

// Team x-ray: every player sees the silhouette of their own living teammates through walls;
// enemies never receive the marker. The server sends each viewer a per-viewer
// SetActorData(MarkVariant) for each teammate; the resource pack's render controller
// `controller.render.player.xbf_xray` draws a depth-ignoring, team-coloured overlay when
// query.mark_variant > 0. The authoritative (broadcast) value of MarkVariant stays 0.
//
// Modes (config/xray.json "mode"):
//   "los"     (default) server-side line of sight: marker only while the teammate is fully occluded
//             (material depthFunc Always).
//   "greater" marker always set for living teammates, client draws only occluded pixels
//             (material depthFunc Greater; depends on the client honouring it).
//   "always"  marker always set, drawn on top of everything.

enum class Team { None = 0, Defender = 1, Attacker = 2 };

struct Config {
    int         version         = 1;
    bool        enabled         = true;
    std::string mode            = "los";
    int         updateInterval  = 2;   // ticks between visibility checks
    int         refreshInterval = 20;  // ticks between re-sending active markers (covers AddPlayer resets)
    float       maxDistance     = 160; // teammates farther than this are not marked
};

// team: which side a player is on (None = lobby/spectator/no team -> neither sees nor is seen)
// alive: whether a player is alive in the current round (dead teammates are not marked)
void init(std::function<Team(Player&)> team, std::function<bool(Player&)> alive);
void shutdown();

Config const& config();

// Clears every marker this viewer currently sees and forgets the state (e.g. on leave).
void resetViewer(Player& viewer);

} // namespace xbf::xray
