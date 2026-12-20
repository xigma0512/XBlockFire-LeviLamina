#pragma once

#include "xbf/api/Output.h"
#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>

namespace xbf::game {

// modules/player/AlliesMarker.ts helpers. The teammate particle loop is NOT ported (replaced by xbf::xray);
// getMarkerTransform/getVarMap remain for the dropped-C4 marker (BombPlantMode::onAlliesMarkerUpdate).
namespace MarkerUtils {

struct MarkerTransform {
    Vec3  location;
    float size;
};

struct Rgba {
    float red;
    float green;
    float blue;
    float alpha;
};
inline constexpr Rgba kGreen{0.f, 1.f, 0.f, 1.f}; // default marker colour
inline constexpr Rgba kBlue{0.f, 0.f, 1.f, 1.f};  // dropped-C4 marker colour

// Where/how large to draw a marker for `targetLocation` as seen by `viewer`: snaps onto the first solid
// block face in between so it stays visible through walls. nullopt when the target is within 2 blocks.
std::optional<MarkerTransform> getMarkerTransform(Player& viewer, Vec3 const& targetLocation);

// Molang variables for particle "xblockfire:allies_mark": variable.color.{r,g,b,a}, variable.width/height.
MolangFloats getVarMap(float size, Rgba const& color = kGreen);

// The every-3-ticks AlliesMarker.updateMark() loop minus the teammate particles: for each online player
// calls activeMode.onAlliesMarkerUpdate(viewer, alive teammates). Modes call it from their setupModeTasks task.
void updateMark();

} // namespace MarkerUtils

} // namespace xbf::game
