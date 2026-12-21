#include "xbf/game/combat/weapon/systems/bullet/BulletAnimation.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace xbf::game::BulletAnimation {

namespace {
struct GunOffset {
    double right;
    double up;
    double forward;
};
constexpr GunOffset GUN_OFFSET = {-0.45, 0.1, 1.5};

// One particle packet draws this much of the line, instead of one per dot. The particle always has 20
// dots at random places along (dx, dy, dz) and hides those past the fraction variable.shown.
constexpr double SEGMENT = 10;

Vec3 getOffsetLocation(Player& player, GunOffset const& offset) {
    Vec3 viewDir = viewDirection(player);
    Vec3 eyePos  = headLocation(player);

    Vec3   right = math::v3(viewDir.z, 0, -viewDir.x);
    double mag   = std::sqrt((double)right.x * right.x + (double)right.z * right.z);

    if (mag < 0.001) {
        Vec2   rot    = rotation(player);
        double radYaw = (rot.y + 90) * (3.14159265358979323846 / 180);
        right         = math::v3(-std::sin(radYaw), 0, std::cos(radYaw));
    } else {
        right = math::v3(right.x / mag, right.y, right.z / mag);
    }

    Vec3 up = math::cross(right, viewDir);

    return math::v3(
        eyePos.x + viewDir.x * offset.forward + right.x * offset.right + up.x * offset.up,
        eyePos.y + viewDir.y * offset.forward + right.y * offset.right + up.y * offset.up,
        eyePos.z + viewDir.z * offset.forward + right.z * offset.right + up.z * offset.up
    );
}

void renderTraceLine(std::vector<Player*> const& viewers, Vec3 const& start, Vec3 const& end) {
    double distance = math::distance(start, end);
    if (distance <= 0) return;
    Vec3 line     = math::scale(math::sub(end, start), SEGMENT / distance);
    int  segments = (int)std::ceil(distance / SEGMENT);

    for (int i = 0; i < segments; ++i) {
        double from = i * SEGMENT;
        Vec3   at   = math::lerp(start, end, from / distance);
        spawnParticleFor(
            viewers,
            "xblockfire:bullet_trajectory",
            at,
            {{"variable.dx", line.x},
             {"variable.dy", line.y},
             {"variable.dz", line.z},
             {"variable.shown", (float)std::min(1.0, (distance - from) / SEGMENT)}}
        );
    }
}

void showTrace(Player& shooter, Vec3 const& muzzlePos, Vec3 const& hitLocation) {
    // PORT-FIX: Dimension.spawnParticle is visible to everyone, which duplicated the tracer once per online player in
    // the original. Everybody in the dimension gets it once; the shooter's own starts further from the camera.
    auto others = playersInDimension(dimensionOf(shooter));
    std::erase(others, &shooter);
    renderTraceLine(others, muzzlePos, hitLocation);

    double totalDist = math::distance(muzzlePos, hitLocation);
    if (totalDist > 2) renderTraceLine({&shooter}, math::lerp(muzzlePos, hitLocation, 2 / totalDist), hitLocation);
}

void spawnBulletHole(int dimId, BlockHit const& raycast) {
    constexpr double offsetValue = 0.02;

    Vec3 offset  = math::v3(0, 0, 0);
    char const* particle = "xblockfire:bullet_hole_xz";
    switch (raycast.face) {
    case BlockFace::Up:
        offset   = math::v3(0, offsetValue, 0);
        particle = "xblockfire:bullet_hole_xz";
        break;
    case BlockFace::Down:
        offset   = math::v3(0, -offsetValue, 0);
        particle = "xblockfire:bullet_hole_xz";
        break;
    case BlockFace::South:
        offset   = math::v3(0, 0, offsetValue);
        particle = "xblockfire:bullet_hole_xy";
        break;
    case BlockFace::North:
        offset   = math::v3(0, 0, -offsetValue);
        particle = "xblockfire:bullet_hole_xy";
        break;
    case BlockFace::East:
        offset   = math::v3(offsetValue, 0, 0);
        particle = "xblockfire:bullet_hole_yz";
        break;
    case BlockFace::West:
        offset   = math::v3(-offsetValue, 0, 0);
        particle = "xblockfire:bullet_hole_yz";
        break;
    }

    // PORT-FIX: faceLocation here is the true hit point relative to the block (a positive face already reads 1 on its
    // axis), unlike the Script API value the original formula added a whole block to: only nudge off the surface.
    Vec3 blockOrigin   = math::v3(raycast.block.x, raycast.block.y, raycast.block.z);
    Vec3 hitLocation   = math::add(blockOrigin, raycast.faceLocation);
    Vec3 spawnLocation = math::add(hitLocation, offset);

    spawnParticle(dimId, particle, spawnLocation);
}
} // namespace

void spawnBulletEffects(Player& shooter, Vec3 const& hitLocation, std::optional<BlockHit> const& raycast) {
    if (raycast) {
        spawnBulletHole(dimensionOf(shooter), *raycast); // the ray was cast in the shooter dimension
    }

    Vec3 muzzlePos = getOffsetLocation(shooter, GUN_OFFSET);

    showTrace(shooter, muzzlePos, hitLocation);
}

} // namespace xbf::game::BulletAnimation
