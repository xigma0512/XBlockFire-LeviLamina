#include "xbf/game/ui/hud/components/Minimap.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace xbf::game::Minimap {

namespace {
constexpr int DIRECTIONS = 12;

struct Cached {
    std::string   text;
    std::uint64_t refresh;
};
std::unordered_map<PlayerId, Cached> cache;

std::string const UNUSED = std::string("S") + std::string(2 * CELL_BITS, 'G');

void appendBits(std::string& out, int cell) {
    for (int bit = CELL_BITS - 1; bit >= 0; --bit) out += (cell >> bit) & 1 ? 'H' : 'G';
}

std::string marker(char kind, Vec3 const& pos, MinimapArea const& area) {
    std::string out(1, kind);
    appendBits(out, cell(pos.x, area.originX, area.size));
    appendBits(out, cell(pos.z, area.originZ, area.size));
    return out;
}

char direction(float yaw) {
    int step = (int)std::lround(yaw / (360.0f / DIRECTIONS)) % DIRECTIONS;
    return (char)('G' + (step + DIRECTIONS) % DIRECTIONS);
}

std::string build(Player& viewer) {
    auto*       watched = TeammateView::watchedBy(viewer);
    auto&       self    = watched ? *watched : viewer; // whose map it is
    Room&       room  = Rooms::of(viewer);
    int         mapId = room.gameMapId();
    auto const& area  = MapRegister::getMap(mapId).minimap;
    auto        team  = MemberManager::getPlayerTeam(viewer);
    int         dim   = dimensionOf(self);
    Vec3        here  = location(self);

    if (area.size <= 0) {
        std::string none = "S";
        for (int i = 0; i < MARKERS; ++i) none += UNUSED;
        return none;
    }

    std::string out(1, (char)('G' + mapId));
    out += marker(direction(rotation(self).y), here, area);

    std::vector<Vec3> mates;
    if (team != TeamEnum::Spectator) {
        for (auto* mate : room.players({.team = team, .is_alive = true})) {
            if (mate != &self && dimensionOf(*mate) == dim) mates.push_back(location(*mate));
        }
    }
    if (mates.size() > (size_t)TEAMMATES) { // a full slot list keeps the nearest ones
        std::ranges::sort(mates, {}, [&](Vec3 const& at) { return at.distanceTo(here); });
        mates.resize(TEAMMATES);
    }
    for (auto const& at : mates) out += marker('G', at, area);
    for (size_t i = mates.size(); i < (size_t)TEAMMATES; ++i) out += UNUSED;

    std::string c4 = UNUSED;
    if (team == TeamEnum::Attacker) {
        if (auto* entity = room.c4().entity(); entity && dimensionOf(*entity) == dim) c4 = marker('G', location(*entity), area);
    }
    return out + c4;
}
} // namespace

int cell(double at, double origin, int size) {
    return std::clamp((int)std::floor((at - origin) * SIZE / size), 0, SIZE - 1);
}

std::string format(Player& viewer) {
    auto  refresh = scheduler().currentTick() / TopBar::REFRESH;
    auto& entry   = cache[idOf(viewer)];
    if (entry.text.empty() || refresh != entry.refresh) entry = {build(viewer), refresh};
    return entry.text;
}

void forget(PlayerId viewer) { cache.erase(viewer); }

} // namespace xbf::game::Minimap
