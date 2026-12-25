#pragma once

#include "mc/deps/core/math/Vec3.h"

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace xbf::game {

// Where a player can walk on a map: one node per floor of each block column, found by walking on from the spawn points.
// Slabs, stairs, jumps of one block and drops of a few blocks count; ladders, swimming and doors that have to be opened
// do not.
class NavGraph {
public:
    // Block columns [minX, maxX) x [minZ, maxZ): it does not go on outside.
    struct Area {
        int dimension, minX, minZ, maxX, maxZ;
    };
    struct Edge {
        int   to;
        float cost;
    };
    struct Node {
        Vec3              pos; // feet
        bool              bombSite = false;
        std::vector<Edge> edges; // drops lead one way only
    };

    explicit NavGraph(Area const& area) : mArea(area) {}

    // A place where players stand. Nothing when there is no ground.
    void addStart(Vec3 const& feet) { mStarts.push_back(feet); }
    // Goes on for about this long. True: everything has been found. Chunks that are not loaded are tried again later.
    bool explore(double budgetMs);

    [[nodiscard]] std::vector<Node> const& nodes() const { return mNodes; }
    // The node a player at `feet` stands on or next to.
    [[nodiscard]] std::optional<int> nearest(Vec3 const& feet) const;
    // How many others go past each node; empty: nobody.
    using Crowd = std::vector<std::uint8_t>;
    // The nodes after `from` up to `to`; empty when there is no way. Another `variation` prefers other ways round, and
    // a way past others counts as longer.
    [[nodiscard]] std::vector<int> findPath(int from, int to, std::uint32_t variation, Crowd const& crowd = {}) const;

private:
    int  nodeAt(int x, int z, double y); // creates it
    bool expand(int index);              // false: not loaded
    bool start(Vec3 const& feet);        // the same

    Area                                       mArea;
    std::vector<Node>                          mNodes;
    std::map<std::pair<int, int>, std::vector<int>> mColumns;
    std::vector<int>                           mOpen, mNotLoaded;
    std::vector<Vec3>                          mStarts; // not found yet
};

} // namespace xbf::game
