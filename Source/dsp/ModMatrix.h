#pragma once
#include "Modulators.h"

namespace stsynth
{

/** A random number of 0..1 that always belongs to the same seed and place. */
inline float dice (std::uint32_t seed, std::int64_t place) noexcept
{
    auto x = (std::uint64_t) place * 0x9e3779b97f4a7c15ull ^ ((std::uint64_t) seed << 32 | seed);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return (float) ((x ^ (x >> 31)) >> 40) * (1.0f / 16777216.0f);
}
/** A seed made from another one. */
inline std::uint32_t reseed (std::uint32_t seed, int index) noexcept { return ((seed ^ (std::uint32_t) (index + 1) * 0x9e3779b9u) * 0x85ebca6bu ^ (seed >> 13)) | 1u; }

/** The routes of a patch sorted by target, with everything worked out that stays the same until they change. What modulate() does,
    made for reading many voices per chunk. */
class ModMatrix
{
public:
    ModMatrix();                                                        // not on the audio thread: makes the ranges
    void set (const PatchData&) noexcept;                               // costs next to nothing when the routes are the same

    bool reaches (int first, int last) const noexcept { return groupAt[(size_t) last] > groupAt[(size_t) first]; }
    bool reads (int source) const noexcept { return ((used >> source) & 1u) != 0; }
    /** Whether any of the targets first..last-1 has one of these sources (bit = ModSource). */
    bool hears (int first, int last, std::uint32_t sources) const noexcept;

    /** Where a target stands, 0..1. `knob`: without modulation. `swing`: how far out each source is (1, or less for an LFO that is
        still rising); a source that swings around the knob rests in the middle of it. */
    float norm (int target, float knob, const SourceValues& v, const SourceValues& swing) const noexcept;
    /** Plain values of the targets first..last-1. `base` and `knobs`: the same without modulation, plain and 0..1. */
    void apply (const Values& base, const Values& knobs, const SourceValues& v, const SourceValues& swing, int first, int last, Values& out) const noexcept;
    /** TargetRanges::toPlain with the logarithms taken beforehand. */
    float toPlain (int target, float norm) const noexcept;

private:
    struct Term { int source = 0; float scale = 0.0f, offset = 0.0f; }; // adds v * scale + swing * offset
    struct Group { int target = 0, first = 0, last = 0; };              // terms
    std::array<Term, (size_t) kMaxRoutes> terms {};
    std::array<Group, (size_t) kMaxRoutes> groups {};
    std::array<std::uint8_t, (size_t) target::count + 1> groupAt {};    // first group whose target is this one or later
    std::uint32_t used = 0;
    int numKnown = -1;
    std::array<ModRoute, (size_t) kMaxRoutes> known {};
    struct Range { float lo = 0.0f, span = 1.0f, power = 1.0f; int kind = 0; };     // kind 0 linear, 1 logarithmic (span = log ratio), 2 bent
    std::array<Range, (size_t) target::count> ranges {};

    float sum (const Group&, const SourceValues&, const SourceValues&) const noexcept;
};

} // namespace stsynth
