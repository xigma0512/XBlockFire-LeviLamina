#pragma once

#include <functional>
#include <string>
#include <vector>

class Actor;
class Player;
class Vec3;

namespace xbf::xray {

// Team x-ray: every player sees their own living teammates in green; enemies never receive the marker. Spectators see
// the living players of both teams, in the colours of the teams.
// The server sends each viewer a per-viewer SetActorData(MarkVariant) for each target; the authoritative
// (broadcast) value of MarkVariant stays 0. The resource pack (gen_rp.py) draws, per query.mark_variant:
//   odd   fully occluded -> silhouette through walls (controller.render.player.xbf_xray, depth Always)
//   even  visible        -> inverted-hull outline   (controller.render.player.xbf_outline)
//   1, 2  teammate: green    3, 4  attacker, for spectators: gold    5, 6  defender, for spectators: blue
// Extra targets (e.g. the C4 for attackers) get mark 1 and are drawn through walls by their own render controller.
//
// Modes (config/xray.json "mode"):
//   "los"     (default) server-side line of sight picks silhouette (occluded) or outline (visible). Blocks are in the way,
//             and what `hidden` of init() adds for a viewer: the outline has a depth test, so smoke covers it.
//   "always"  silhouette always, drawn on top of everything.

enum class Team { None, Defender, Attacker, Spectator };

// The mark of a living target on this viewer's client. 0: must not be seen.
constexpr int markFor(Team viewer, Team target, bool visible) {
    if (target != Team::Attacker && target != Team::Defender) return 0;
    int silhouette = 0;
    if (viewer == target) silhouette = 1;
    else if (viewer == Team::Spectator) silhouette = target == Team::Attacker ? 3 : 5;
    else return 0;
    return visible ? silhouette + 1 : silhouette;
}

struct Config {
    int         version         = 2;
    bool        enabled         = true;
    std::string mode            = "los";
    bool        outline         = true; // outline visible targets (mode "los")
    int         updateInterval  = 2;    // ticks between visibility checks
    int         refreshInterval = 20;   // ticks between re-sending active markers (covers AddPlayer resets)
    float       maxDistance     = 160;  // targets farther than this are not marked
};

using HiddenTest = std::function<bool(Player& viewer, Vec3 const& from, Vec3 const& to)>;
// Players of different groups (rooms) do not see each other.
using GroupOf = std::function<int(Player&)>;

// team: which side a player is on. The dead keep their team. Spectator = sees both teams, is not seen;
//       None = neither sees nor is seen
// alive: whether a player is alive in the current round (the dead are not marked)
// hidden: whether something else than a block is between two points for this viewer
// group: none given = everybody is in one
// extra: additional actors this viewer (not None) sees through walls (mark 1), e.g. the C4 for attackers. May be empty.
void init(
    std::function<Team(Player&)>                team,
    std::function<bool(Player&)>                alive,
    std::function<std::vector<Actor*>(Player&)> extra = {},
    HiddenTest                                  hidden = {},
    GroupOf                                     group  = {}
);
void shutdown();

} // namespace xbf::xray
