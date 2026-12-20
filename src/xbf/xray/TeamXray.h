#pragma once

#include <functional>
#include <string>
#include <vector>

class Actor;
class Player;

namespace xbf::xray {

// Team x-ray: every player sees their own living teammates in green; enemies never receive the marker.
// The server sends each viewer a per-viewer SetActorData(MarkVariant) for each teammate; the authoritative
// (broadcast) value of MarkVariant stays 0. The resource pack draws, per query.mark_variant:
//   1  teammate fully occluded -> green silhouette through walls (controller.render.player.xbf_xray, depth Always)
//   2  teammate visible        -> green inverted-hull outline   (controller.render.player.xbf_outline)
// Extra targets (e.g. the C4 for attackers) get mark 1 and are drawn through walls by their own render controller.
//
// Modes (config/xray.json "mode"):
//   "los"     (default) server-side line of sight picks silhouette (occluded) or outline (visible).
//   "always"  silhouette always, drawn on top of everything.

enum class Team { None = 0, Defender = 1, Attacker = 2 };

struct Config {
    int         version         = 2;
    bool        enabled         = true;
    std::string mode            = "los";
    bool        outline         = true; // outline visible teammates (mode "los")
    int         updateInterval  = 2;    // ticks between visibility checks
    int         refreshInterval = 20;   // ticks between re-sending active markers (covers AddPlayer resets)
    float       maxDistance     = 160;  // targets farther than this are not marked
};

// team: which side a player is on (None = lobby/spectator/no team -> neither sees nor is seen)
// alive: whether a player is alive in the current round (dead teammates are not marked)
// extra: additional actors this viewer sees through walls (mark 1), e.g. the C4 for attackers. May be empty.
void init(
    std::function<Team(Player&)>                team,
    std::function<bool(Player&)>                alive,
    std::function<std::vector<Actor*>(Player&)> extra = {}
);
void shutdown();

Config const& config();

// Clears every marker this viewer currently sees and forgets the state (e.g. on leave).
void resetViewer(Player& viewer);

} // namespace xbf::xray
