#include "xbf/game/combat/weapon/systems/knife/KnifeMark.h"
#include "xbf/game/player/RoomAudience.h"

#include "xbf/api/Math.h"
#include "xbf/api/Output.h"

#include <cmath>

namespace xbf::game::KnifeMark {

namespace {
constexpr double HALF_LENGTH = 0.24; // blocks
constexpr double OFF_SURFACE = 0.02; // like the bullet holes

struct Side {
    Vec3        normal;
    char const* particle; // drawn flat in this plane
};

Side sideOf(BlockFace face) {
    switch (face) {
    case BlockFace::Up: return {math::v3(0, 1, 0), "xblockfire:knife_mark_xz"};
    case BlockFace::Down: return {math::v3(0, -1, 0), "xblockfire:knife_mark_xz"};
    case BlockFace::South: return {math::v3(0, 0, 1), "xblockfire:knife_mark_xy"};
    case BlockFace::North: return {math::v3(0, 0, -1), "xblockfire:knife_mark_xy"};
    case BlockFace::East: return {math::v3(1, 0, 0), "xblockfire:knife_mark_yz"};
    case BlockFace::West: break;
    }
    return {math::v3(-1, 0, 0), "xblockfire:knife_mark_yz"};
}

// How far the scratch goes in this direction: not past the edge of the wall into the air.
Vec3 end(int dimId, Vec3 const& at, Vec3 const& along, Vec3 const& normal) {
    for (double length = HALF_LENGTH; length > 0.05; length /= 2) {
        Vec3 to = math::add(at, math::scale(along, length));
        if (getBlockFromRay(dimId, math::add(to, math::scale(normal, 0.05)), math::scale(normal, -1), 0.1f)) return to;
    }
    return at;
}
} // namespace

void spawn(RoomId room, int dimId, BlockHit const& hit, Vec3 const& view, double slope) {
    auto [normal, particle] = sideOf(hit.face);

    Vec3 right = math::cross(view, math::v3(0, 1, 0));
    right      = math::length(right) < 1e-3 ? math::v3(1, 0, 0) : math::normalize(right);
    Vec3 up    = math::normalize(math::cross(right, view));
    Vec3 cut   = math::add(math::scale(right, std::cos(slope)), math::scale(up, std::sin(slope)));

    // The line on the wall that the player sees at this angle.
    double facing = math::dot(view, normal);
    if (std::abs(facing) < 0.05) return; // along the wall
    Vec3 along = math::normalize(math::sub(cut, math::scale(view, math::dot(cut, normal) / facing)));

    Vec3 from = end(dimId, hit.hitPos, math::scale(along, -1), normal), to = end(dimId, hit.hitPos, along, normal);
    Vec3 line = math::sub(to, from);
    if (math::length(line) < 0.05) return;
    RoomAudience::particle(
        room,
        dimId,
        particle,
        math::add(from, math::scale(normal, OFF_SURFACE)),
        {{"variable.dx", line.x}, {"variable.dy", line.y}, {"variable.dz", line.z}}
    );
}

} // namespace xbf::game::KnifeMark
