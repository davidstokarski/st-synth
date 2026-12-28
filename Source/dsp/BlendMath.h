#pragma once
#include "../Params.h"

/*  The map: how much of each source sounds at a place, and where a path is at a time. Shared by sound and picture. All (audio). */

namespace stsynth
{

struct MapPoint { float x = 0.5f, y = 0.5f; bool operator== (const MapPoint&) const = default; };   // 0..1, y down

constexpr int kMaxPathPoints = 32;
struct PathData
{
    int count = 0;
    std::array<MapPoint, kMaxPathPoints> points {};
};

namespace blend
{
    using Peaks = std::array<MapPoint, kNumSources>;

    /** Gains (squares sum to 1) of the four sources at `at`. Only sources in `audible` (bit 0 = A) take part. focus 0..1: wide to narrow.
        blend: by distance to each peak. morph: between the two nearest. vector: by the corners of the window (A top left, B top right,
        C bottom right, D bottom left), wherever the peaks are. */
    std::array<float, kNumSources> gains (BlendMode, const Peaks&, unsigned audible, MapPoint at, float focus) noexcept;

    /** The place on a path at `phase` (0..1, one round). drawn: a closed smooth curve through the points; `smooth` 0..1 rounds its corners
        (0 = straight lines). still: the first point. wander: a slow random walk that depends only on phase + `seed` (phase may run on past 1). */
    MapPoint along (PathType, const PathData&, double phase, float smooth, std::uint32_t seed = 0) noexcept;
}

} // namespace stsynth
