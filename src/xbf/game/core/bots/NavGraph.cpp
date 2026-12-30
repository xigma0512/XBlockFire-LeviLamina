#include "xbf/game/core/bots/NavGraph.h"

#include "xbf/api/Math.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Raycast.h"
#include "xbf/game/core/c4/BombSite.h"

#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

namespace xbf::game {

namespace {
constexpr double HALF_WIDTH = 0.3;
constexpr double HEIGHT     = 1.8;
constexpr double STEP       = 0.6; // without a jump
constexpr double JUMP       = 1.2;
constexpr double DROP       = 3; // no damage
constexpr double TOUCHING   = 0.01;
constexpr int    MAX_NODES  = 40000; // a map has about a seventh of it
constexpr double CROWDED    = 0.5;   // longer for each of the others who go there

Vec3 middleOf(int x, int z, double y) { return math::v3(x + 0.5, y, z + 0.5); }

bool overlaps(AABB const& box, double x, double z) {
    double r = HALF_WIDTH - TOUCHING;
    return box.max.x > x - r && box.min.x < x + r && box.max.z > z - r && box.min.z < z + r;
}

// Room for a player from `from` to `to` (y).
bool isFree(std::vector<AABB> const& boxes, double x, double z, double from, double to) {
    return std::ranges::none_of(boxes, [&](AABB const& box) {
        return box.max.y > from + TOUCHING && box.min.y < to - TOUCHING && overlaps(box, x, z);
    });
}

// The heights at which a player can stand here.
std::vector<double> floorsAt(std::vector<AABB> const& boxes, double x, double z, double from, double to) {
    std::vector<double> floors;
    for (auto const& box : boxes) {
        double y = box.max.y;
        if (y < from - TOUCHING || y > to + TOUCHING || !overlaps(box, x, z) || !isFree(boxes, x, z, y, y + HEIGHT)) continue;
        if (std::ranges::none_of(floors, [&](double other) { return std::abs(other - y) < 0.05; })) floors.push_back(y);
    }
    return floors;
}

// The whole body on the way from a to b, at the height of the higher one, and down from there.
bool isWayFree(std::vector<AABB> const& boxes, Vec3 const& a, Vec3 const& b) {
    double y = std::max(a.y, b.y);
    if (!isFree(boxes, b.x, b.z, b.y, y + HEIGHT)) return false;
    for (double t : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        Vec3 at = math::lerp(a, b, t);
        if (!isFree(boxes, at.x, at.z, y, y + HEIGHT)) return false;
    }
    return true;
}

// 1..2, the same for a whole part of the map.
double detour(Vec3 const& pos, std::uint32_t variation) {
    constexpr int PART = 12; // blocks
    std::uint32_t hash = variation;
    for (int value : {(int)std::floor(pos.x / PART), (int)std::floor(pos.z / PART)}) {
        hash = (hash ^ (std::uint32_t)value) * 0x9E3779B1u;
        hash ^= hash >> 15;
    }
    return 1 + (hash % 1000) / 1000.0;
}
} // namespace

int NavGraph::nodeAt(int x, int z, double y) {
    auto& column = mColumns[{x, z}];
    for (int index : column)
        if (std::abs(mNodes[index].pos.y - y) < 0.05) return index;
    int  index = (int)mNodes.size();
    Vec3 pos   = middleOf(x, z, y);
    mNodes.push_back({pos, isBombSite(mArea.dimension, pos), {}});
    column.push_back(index);
    mOpen.push_back(index);
    return index;
}

bool NavGraph::start(Vec3 const& feet) {
    int x = (int)std::floor(feet.x), z = (int)std::floor(feet.z);
    if (!areChunksLoaded(mArea.dimension, BlockPos{x, (int)std::floor(feet.y), z}, 2)) return false;
    Vec3   low = math::v3(x - 1, feet.y - 2, z - 1), high = math::v3(x + 2, feet.y + 1 + HEIGHT, z + 2);
    auto   boxes = solidBoxes(mArea.dimension, low, high);
    auto   floors = floorsAt(boxes, x + 0.5, z + 0.5, feet.y - 2, feet.y + STEP);
    if (!floors.empty()) nodeAt(x, z, std::ranges::max(floors));
    return true;
}

bool NavGraph::expand(int index) {
    Vec3 const from = mNodes[index].pos;
    int const  x = (int)std::floor(from.x), z = (int)std::floor(from.z);
    if (!areChunksLoaded(mArea.dimension, BlockPos{x, (int)std::floor(from.y), z}, 2)) return false;

    auto boxes = solidBoxes(
        mArea.dimension,
        math::v3(x - 1, from.y - DROP - 1, z - 1),
        math::v3(x + 2, from.y + JUMP + HEIGHT, z + 2)
    );
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dz = -1; dz <= 1; ++dz) {
            int nx = x + dx, nz = z + dz;
            if ((!dx && !dz) || nx < mArea.minX || nx >= mArea.maxX || nz < mArea.minZ || nz >= mArea.maxZ) continue;
            bool diagonal = dx && dz;
            for (double y : floorsAt(boxes, nx + 0.5, nz + 0.5, from.y - DROP, from.y + JUMP)) {
                Vec3   to    = middleOf(nx, nz, y);
                double climb = y - from.y;
                if ((diagonal && std::abs(climb) > STEP) || !isWayFree(boxes, from, to)) continue;
                double cost   = diagonal ? 1.42 : 1;
                if (std::abs(climb) > STEP) cost += 2; // rather take the stairs
                int target = nodeAt(nx, nz, y);        // may move mNodes
                mNodes[index].edges.push_back({target, (float)cost});
            }
        }
    }
    return true;
}

bool NavGraph::explore(double budgetMs) {
    double begin = preciseClock::steadyMs();
    std::erase_if(mStarts, [this](Vec3 const& feet) { return start(feet); });
    if (mOpen.empty()) mOpen.swap(mNotLoaded);
    while (!mOpen.empty() && (int)mNodes.size() < MAX_NODES) {
        int index = mOpen.back();
        mOpen.pop_back();
        if (!expand(index)) mNotLoaded.push_back(index);
        if (preciseClock::steadyMs() - begin > budgetMs) return false;
    }
    return (mOpen.empty() && mNotLoaded.empty() && mStarts.empty()) || (int)mNodes.size() >= MAX_NODES;
}

std::optional<int> NavGraph::nearest(Vec3 const& feet) const {
    constexpr int      REACH = 2; // columns
    std::optional<int> best;
    double             bestDistance = std::numeric_limits<double>::max();
    int                x = (int)std::floor(feet.x), z = (int)std::floor(feet.z);
    for (int dx = -REACH; dx <= REACH; ++dx) {
        for (int dz = -REACH; dz <= REACH; ++dz) {
            auto it = mColumns.find({x + dx, z + dz});
            if (it == mColumns.end()) continue;
            for (int index : it->second) {
                Vec3   way      = math::sub(mNodes[index].pos, feet);
                double distance = std::hypot(way.x, way.z) + 2 * std::abs(way.y); // rather not another floor
                if (distance >= bestDistance) continue;
                best         = index;
                bestDistance = distance;
            }
        }
    }
    return best;
}

std::vector<int> NavGraph::findPath(int from, int to, std::uint32_t variation, Crowd const& crowd) const {
    if (from == to) return {to};
    using Entry = std::pair<double, int>; // estimated length of the whole way, node
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    std::vector<double> cost(mNodes.size(), std::numeric_limits<double>::max());
    std::vector<int>    previous(mNodes.size(), -1);
    auto                left = [&](int index) {
        Vec3 way = math::sub(mNodes[to].pos, mNodes[index].pos);
        return std::hypot(way.x, way.z);
    };
    cost[from] = 0;
    open.push({left(from), from});
    while (!open.empty()) {
        auto [estimate, index] = open.top();
        open.pop();
        if (index == to) break;
        if (estimate > cost[index] + left(index) + 1e-6) continue; // a shorter way has been found since
        for (auto const& edge : mNodes[index].edges) {
            double next = edge.cost * detour(mNodes[edge.to].pos, variation);
            if (edge.to < (int)crowd.size()) next *= 1 + CROWDED * crowd[edge.to];
            next += cost[index];
            if (next >= cost[edge.to]) continue;
            cost[edge.to]     = next;
            previous[edge.to] = index;
            open.push({next + left(edge.to), edge.to});
        }
    }
    std::vector<int> path;
    if (previous[to] < 0) return path;
    for (int index = to; index != from; index = previous[index]) path.push_back(index);
    std::ranges::reverse(path);
    return path;
}

} // namespace xbf::game
