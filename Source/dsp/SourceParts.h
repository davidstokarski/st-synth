#pragma once
#include "Sources.h"

/*  Inside of the sources: what the four generators share. Only the Source*.cpp files include this.

    A generator gets a Chunk (at most kMaxChunk samples), overwrites left and right, and works at any rate. Signals are at
    kSteady rms when a steady tone sounds. */

namespace stsynth::source
{
using namespace st::dsp;

constexpr float kSteady = 0.2511886f;                       // -12 dBFS rms
constexpr float kGrainTrim = 0.615f;                        // for grains, behind the warps: they add up to peaks by chance
constexpr float kMostGain = 3.0f;                           // for content that is mostly silence between peaks
constexpr int kRoom = kMaxChunk + 8;                        // buffers of a chunk; loops may run up to 3 samples past n
constexpr float kStartsApart = 0.08f;                       // cycles that two notes may begin apart at full drift, besides the random phase
constexpr float kPi1 = 3.14159265f, kTwoPi1 = 6.2831853f;

/** From where the last chunk ended to where this one ends. */
struct Span
{
    float from = 0.0f, to = 0.0f;
    float at (float t) const noexcept { return from + (to - from) * t; }
    void glideTo (float v) noexcept { from = to; to = v; }
    void jumpTo (float v) noexcept  { from = to = v; }
};

struct Chunk
{
    int n = 0;
    float drift = 0.0f;                                     // 0..1, the voice's
    double rate = 48000.0;
    double hzFrom = 440.0, hzTo = 440.0;
    Span position, detune, blend, phase, spray, size, amount[2];
    Warp warp[2] { Warp::off, Warp::off };
    const float* shift = nullptr;                           // FM: how many cycles ahead of its place to read, per sample; null = none
    const Settings::Source* fixed = nullptr;
    bool has (Warp a, Warp b) const noexcept { return (warp[0] >= a && warp[0] <= b) || (warp[1] >= a && warp[1] <= b); }
};

struct Random
{
    std::uint32_t s = 0x9e3779b9u;
    void seed (std::uint32_t v) noexcept { s = (v ^ 0x5bd1e995u) * 0x9e3779b1u; s ^= s >> 15; if (s == 0) s = 1; for (int i = 0; i < 4; ++i) next(); }
    std::uint32_t next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float unit() noexcept  { return (float) (next() >> 8) * 5.9604645e-8f; }        // 0..1
    float swing() noexcept { return 2.0f * unit() - 1.0f; }                         // -1..1
};

//==============================================================================
/** Slow, irregular curves for every copy, each at a pace of its own and none like another: smooth curves through random points one third
    of a second to a second apart. Worked out every 5 ms with straight lines in between, so the size of the chunks makes no difference. */
class Wander
{
public:
    enum What { pitch, level, side, numWhats };
    void prepare (double rate) noexcept { every = juce::jmax (16, (int) (0.005 * rate)); begun = 0; }
    void start (std::uint32_t seed) noexcept { random.seed (seed); begun = done = 0; }
    /** On by n samples. A copy that was not there before begins anywhere on its curves. */
    void advance (int n, int copies) noexcept;
    /** Now: -1..1, 0.4 rms. */
    float at (What w, int u) const noexcept { const auto& k = walks[(size_t) u][(size_t) w]; return k.from + (k.to - k.from) * (float) done / (float) every; }
private:
    struct Walk
    {
        std::array<float, 4> points {};
        float t = 0.0f, pace = 0.0f, from = 0.0f, to = 0.0f;                // way to the next point, and by how much every step
        float value() const noexcept;
    };
    void step (Walk&) noexcept;
    std::array<std::array<Walk, numWhats>, kMaxUnison> walks {};
    Random random;
    int every = 480, done = 0, begun = 0;
};

/** Copies of a source side by side: where each sits in pitch and in the stereo picture. */
struct Unison
{
    int count = 0;
    std::array<float, kMaxUnison> place {};                 // -1..1 of the detune, sorted, no two gaps alike
    std::array<float, kMaxUnison> panLeft {}, panRight {};  // 1 = centre
    std::array<bool, kMaxUnison> centre {};
    std::array<float, kMaxUnison> strayed {};               // octaves away from its place at the moment
    std::array<float, kMaxUnison> strayLeft {}, strayRight {};      // the same for its level, 1 = where it belongs
    float strays = 0.0f;                                    // how far they stray, octaves rms

    Unison() noexcept { still(); }
    void arrange (int copies) noexcept;
    /** Where the copies are now: a stack that beats in a fixed pattern sounds like a machine. A copy strays by a cent or two at most, less
        when the copies are close together, and not at all without drift or detune. */
    void stray (const Wander&, float drift, float detune) noexcept;
    void still() noexcept { strayed.fill (0.0f); strayLeft.fill (1.0f); strayRight.fill (1.0f); strays = 0.0f; }
    /** Gains for this balance; the power of each side adds up to 1. */
    void weigh (float blend, float* left, float* right) const noexcept;
    /** Frequency of copy u: detune 0..1 with a square law, 1 = the outer copies a semitone away. */
    double ratio (int u, float detune) const noexcept { return quickExp2 (place[(size_t) u] * detune * detune * (1.0 / 12.0) + strayed[(size_t) u]); }
    /** Of the highest copy, or a hair above it. */
    double highest (float detune) const noexcept { return quickExp2 (place[(size_t) (count - 1)] * detune * detune * (1.0 / 12.0) + 2.5 * strays); }
    /** Spread of the frequencies (standard deviation, as part of the frequency). */
    float spread (float detune, const float* gains) const noexcept;
};

/** Copies that start in step are louder than copies that have drifted apart. This knows how far they still are in step and holds
    the level: exact for no detune at all, and on average while they drift. */
struct InStep
{
    float excess = 0.0f, drifted = 0.0f, gain = 1.0f;       // power above that of strangers; standard deviation of the phases, radians
    void begin (const float* phases, const float* gains, int count) noexcept;
    void beginEqual (float randomness, const float* gains, int count) noexcept;    // every partial scattered over `randomness` cycles
    /** After `cycles` more periods with this spread. Returns the gain. */
    float after (double cycles, float spread) noexcept;
};

//==============================================================================
/*  The four-point curve for everything that is oversampled four times or more (a cycle of 2048 with at most 512 harmonics, a ring
    at twice the rate): a cubic fitted for the least images there. It dulls the top a little, so what it reads is made brighter by
    lift() beforehand; both together are flat, images stay 100 dB below a saw. Reads between p[1] and p[2]. */
inline Float4 curve4 (Float4 a, Float4 b, Float4 c, Float4 d, Float4 fraction) noexcept
{
    const Float4 z = fraction - four (0.5f), e1 = c + b, o1 = c - b, e2 = d + a, o2 = d - a;
    const Float4 c0 = e1 * four (0.46567255f) + e2 * four (0.034327297f), c1 = o1 * four (0.53743831f) + o2 * four (0.15429463f);
    const Float4 c2 = e1 * four (-0.2519421f) + e2 * four (0.25194745f), c3 = o1 * four (-0.4689607f) + o2 * four (0.1557880f);
    return ((c3 * z + c2) * z + c1) * z + c0;
}
/** What curve4 takes from a frequency, given back. w = frequency / rate of the points, up to 1/4. */
inline float lift (float w) noexcept
{
    const float z = w * w;
    return 0.99997937f + z * (7.6710716f + z * (30.875445f + z * 131.27054f));
}

/** What an oscillator leaves of a frequency: -1 dB at 6 kHz, -3 at 12, -6 at 18, by the frequency itself and not by the number of the
    harmonic, as the last stage of a real one does it. Without it every bright cycle has the same steady hiss on top, whatever the key. */
inline float topOf (float hz) noexcept { const float z = hz * hz * (1.0f / 1.44e8f); return 1.0f / std::sqrt (1.0f + z * (1.0f + 0.144f * z)); }
/** The key that pictures are drawn for, where a cycle depends on it: a low A. */
constexpr float kPictureHz = 110.0f;
/** Where a sync starts over and a fold turns round, the old way fades into the new one for this long: it tears, but does not spray. */
constexpr float kEdgeSeconds = 1.1e-4f;

/** lift() and topOf() together as a filter of five points over a cycle that is only mixed. The points lie `apart` from each other, as far
    as it takes for the filter to repeat between 64 and 128 kHz: within 0.2 dB up to 20 kHz at any pitch, and never more than 1 above. */
struct Rounding
{
    static constexpr int kMostApart = 512;
    float hz = 0.0f, middle = 1.0f, inner = 0.0f, outer = 0.0f;
    int apart = 1;
    void aim (float hz) noexcept;
};

/** Whole numbers for phases that wrap by themselves: 2^32 = one cycle. */
#if defined (__clang__) || defined (__GNUC__)
typedef std::uint32_t Phase4 __attribute__ ((vector_size (16)));
typedef std::int32_t Whole4 __attribute__ ((vector_size (16)));
inline Phase4 phases (std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) noexcept { return Phase4 { a, b, c, d }; }
inline Phase4 loadPhases (const std::uint32_t* p) noexcept { Phase4 v; std::memcpy (&v, p, sizeof (v)); return v; }
/** Upper bits = place in a table of 2^bits, lower bits = the way to the next point. */
inline Float4 split (Phase4 p, int bits, int* index) noexcept
{
    const int shift = 32 - bits;
    const Phase4 whole = p >> shift, rest = p & (std::uint32_t) ((1u << shift) - 1u);
    std::memcpy (index, &whole, sizeof (whole));
    return __builtin_convertvector ((Whole4) rest, Float4) * four (1.0f / (float) (1u << shift));
}
#elif defined (ST_SIMD_SSE2)
struct Phase4 { __m128i v; };
inline Phase4 operator+ (Phase4 a, Phase4 b) noexcept { return { _mm_add_epi32 (a.v, b.v) }; }
inline Phase4 phases (std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) noexcept { return { _mm_set_epi32 ((int) d, (int) c, (int) b, (int) a) }; }
inline Phase4 loadPhases (const std::uint32_t* p) noexcept { return { _mm_loadu_si128 (reinterpret_cast<const __m128i*> (p)) }; }
inline Float4 split (Phase4 p, int bits, int* index) noexcept
{
    const int shift = 32 - bits;
    _mm_storeu_si128 (reinterpret_cast<__m128i*> (index), _mm_srl_epi32 (p.v, _mm_cvtsi32_si128 (shift)));
    return Float4 (_mm_cvtepi32_ps (_mm_and_si128 (p.v, _mm_set1_epi32 ((int) ((1u << shift) - 1u))))) * four (1.0f / (float) (1u << shift));
}
#else
struct Phase4 { std::uint32_t v[4]; };
inline Phase4 operator+ (Phase4 a, Phase4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; }
inline Phase4 phases (std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) noexcept { return { { a, b, c, d } }; }
inline Phase4 loadPhases (const std::uint32_t* p) noexcept { return { { p[0], p[1], p[2], p[3] } }; }
inline Float4 split (Phase4 p, int bits, int* index) noexcept
{
    const int shift = 32 - bits;
    float f[4];
    for (int i = 0; i < 4; ++i) { index[i] = (int) (p.v[i] >> shift); f[i] = (float) (int) (p.v[i] & ((1u << shift) - 1u)); }
    return load4 (f) * four (1.0f / (float) (1u << shift));
}
#endif
/** Whole part and rest of four numbers from 0 on. */
inline Float4 split (Float4 x, int* whole) noexcept
{
   #if defined (__clang__) || defined (__GNUC__)
    const Whole4 k = __builtin_convertvector (x, Whole4);
    std::memcpy (whole, &k, sizeof (k));
    return x - __builtin_convertvector (k, Float4);
   #elif defined (ST_SIMD_SSE2)
    const __m128i k = _mm_cvttps_epi32 (x.v);
    _mm_storeu_si128 (reinterpret_cast<__m128i*> (whole), k);
    return x - Float4 (_mm_cvtepi32_ps (k));
   #else
    float f[4];
    for (int i = 0; i < 4; ++i) { whole[i] = (int) lane (x, i); f[i] = (float) whole[i]; }
    return x - load4 (f);
   #endif
}
/** Cycles as a phase, wrapped. */
inline std::uint32_t toPhase (double cycles) noexcept { return (std::uint32_t) (std::int64_t) ((cycles - std::floor (cycles)) * 4294967296.0); }

/** Hann window over t = 0..1. */
inline Float4 hann (Float4 t) noexcept
{
    const Float4 y = t - four (0.5f), z = y * y;            // cos (pi y) squared
    const Float4 c = four (1.0f) + z * (four (-4.9348022f) + z * (four (4.0587121f) + z * (four (-1.3352627f) + z * four (0.2353306f) - z * z * four (0.0258069f))));
    return c * c;
}
/** Sine and cosine of `count` angles in cycles (any size below 1000). */
void sinesOf (const float* cycles, float* sine, float* cosine, int count) noexcept;

/** Where the way from one point to the next (0..1) lies in a table with a row for each of `steps` parts of it and one for its end. A way that
    is a hair short of 1 is 1 as a float: that is the end of the last part, not the start of another. */
inline int rowOf (float way, int steps, float& rest) noexcept
{
    const float x = way * (float) steps;
    const int row = juce::jmin (steps - 1, (int) x);
    rest = x - (float) row;
    return row;
}

/** A recording's gain: its loudest part at kSteady, unless a peak would then stand above kHighest (what is struck is soft after its first
    moment, and four of them at once shall still fit). At most 12 dB up. */
constexpr float kHighest = 0.64f;
inline float levelFor (const Loudness& d) noexcept { return juce::jmin (4.0f, kSteady / juce::jmax (1.0e-6f, d.loudest), kHighest / juce::jmax (1.0e-6f, d.peak)); }

/** Where the cuts stand for an amount, and what they do to a frequency (for pictures). */
inline float cutHz (Warp w, float amount) noexcept { return w == Warp::lowCut ? 20.0f * quickExp (amount * 5.9914645f) : 20000.0f * quickExp (amount * -5.8091430f); }   // 20 .. 8000, 20000 .. 60
inline float cutWet (float amount) noexcept { return juce::jmin (1.0f, amount * 25.0f); }
std::complex<double> cutResponse (Warp, float amount, double hz) noexcept;
inline float crushRate (float amount) noexcept   { return 32000.0f * quickExp (amount * -3.5755508f); }      // Hz, down to 900
inline float crushLevels (float amount) noexcept { return quickExp ((12.0f - 10.0f * amount) * 0.6931472f); }  // steps from 0 to 1

/** The saturation of the drive warp; slope 1 at rest. */
const analog::Curve& driveCurve() noexcept;
inline float drivePush (float amount) noexcept { return quickDbToGain (36.0f * amount); }

//==============================================================================
/** Where re and im of a transform begin. Apple's rounds differently off these boundaries, and the same note would not be the same to the
    last bit from one run to the next. */
constexpr size_t kTransformAlign = 64;

/** What a generator only needs while it works: nothing in here is remembered from one call to the next. */
struct Workbench
{
    RealFft small { 11 }, large { 12 };
    static constexpr int kPad = 8;                          // bins beside a transform of 2048, for partials at its edges
    std::vector<float> bins = std::vector<float> ((size_t) (kPad + 1024 + kPad) * 4);       // x { left re, left im, right re, right im }
};

/** One cycle, ready to be read by any number of copies: frames mixed, warped, limited to what may sound, the top rounded. */
struct Cycle
{
    static constexpr int kLargest = 4096;
    int bits = 11;                                          // 2^bits points
    float gain = 1.0f;                                      // what brings them to kSteady
    alignas (16) std::array<float, kLargest + 8> points {};
};
struct CycleShape
{
    float position = 0.0f;
    Warp warp[2] { Warp::off, Warp::off };
    float amount[2] { 0.0f, 0.0f };
    float harmonics = 1024.0f;                              // the first one that must not sound
    float hz = kPictureHz;
};

class WavetableVoice
{
public:
    void prepare (double rate, Workbench&);
    void start (const Chunk&, const Wavetable&, const Unison&, Random&) noexcept;
    /** The next render() begins with a new cycle at once (after the table or the kind of warp changed). */
    void refresh() noexcept { fresh = true; }
    void render (const Chunk&, const Wavetable&, const Unison&, float* left, float* right) noexcept;
    /** Drive can be part of the cycle (nothing folds back then) unless something that is not comes before it. */
    static bool drivesInside (const Warp (&)[2], int slot) noexcept;
private:
    void tick (const Chunk&, const Wavetable&, const Unison&, float t) noexcept;
    void build (Cycle&, const Wavetable&, const CycleShape&) noexcept;

    Workbench* bench = nullptr;
    Cycle cycles[2];
    int now = 0;                                            // cycles[now] sounds or is being faded to
    bool fading = false, fresh = true;
    float fade = 0.0f, fadeStep = 0.0f;
    int tickLength = 64, left = 0;                          // samples until the cycle may change again
    CycleShape built;
    Rounding rounding;
    float slope = 0.0f, slopeSum = 0.0f, lastShift = 0.0f;  // FM: how fast it moves the place, cycles per sample
    std::array<std::uint32_t, kMaxUnison> phase {};
    std::array<double, kMaxUnison> step {};                 // cycles per sample at the end of the last chunk
    std::array<float, kMaxUnison> gainLeft {}, gainRight {};
    InStep inStep;
};

//==============================================================================
struct Partials
{
    std::array<float, Spectrum::kPartials> ratio, level, breath;    // x fundamental; power adds up to 1; 0..1
    float blur = 0.0f;                                              // 0..1: how much the phases wander
};
void shapePartials (const Spectrum&, float position, const Warp (&)[2], const float (&amount)[2], Partials&) noexcept;

class SpectralVoice
{
public:
    void prepare (double rate, Workbench&);
    void start (const Chunk&, const Spectrum&, const Unison&, Random&) noexcept;
    void render (const Chunk&, const Spectrum&, const Unison&, Random&, float* left, float* right) noexcept;
private:
    static constexpr int kSize = 2048, kHop = kSize / 4, kRing = 4096, kPad = Workbench::kPad;
    void addFrame (const Chunk&, float t, const Spectrum&, const Unison&, Random&) noexcept;

    void roam (float drift, float hz, Random&) noexcept;
    double baseAt (std::int64_t ringSample) const noexcept;

    Workbench* bench = nullptr;
    double ringRate = 96000.0, base = 440.0;                // base: the fundamental the newest frame is written for; the reader makes up the difference
    std::array<double, 8> bases {};                         // of the last frames, by the number of the frame
    std::int64_t written = 0, place = 0;                    // ring samples that are complete; where it is read, in 1 / 2^20 of a sample
    double step = 1.0;                                      // ring samples per sample, at the end of the last chunk
    int reach = 0;                                          // FM may read this far to both sides
    bool first = true;                                      // no frame yet
    float phaseKnob = 0.0f, scatter = 1.0f, late = 0.0f;    // late: where this note begins besides that, cycles
    std::vector<float> ring[2], tail[2];
    std::vector<float> phase;                               // [unison][partial], cycles
    std::array<float, Spectrum::kPartials> pace {};         // cycles per hop of the newest frame, without detune
    std::array<float, kMaxUnison> paceOf {};                // detune of the copies in the newest frame
    std::array<float, Spectrum::kPartials> wander[2] {}, breathRe[2] {}, breathIm[2] {};
    bool wandering = false;
    std::array<float, Spectrum::kPartials> swell {}, lean {}, swellTo {}, leanTo {};        // drift: 0 = as the spectrum has it, in the middle
    bool roams = false;
    int turn = 0;
    float slope = 0.0f, lastShift = 0.0f;                   // FM: how fast it moves the place, cycles per sample
    Partials partials;
    InStep inStep;
    int faded = 0;
};

//==============================================================================
class GranularVoice
{
public:
    static constexpr int kGrains = 64;
    void prepare (double r) { rate = r; reset(); }
    void reset() noexcept { for (auto& g : grains) g.on = false; }
    void start (const Chunk&, const SampleData&, const Unison&, Random&) noexcept;
    void render (const Chunk&, const SampleData&, const Unison&, Random&, float* left, float* right) noexcept;
    int getGrains (float* places, float* loudness, int max) const noexcept;
    int getGrains (SoundingGrain*, int slots) const noexcept;
private:
    struct Grain
    {
        bool on = false;
        int wait = 0;                                       // samples of this chunk before it begins
        double at = 0.0;                                    // frame of the recording
        float t = 0.0f, tStep = 0.0f;                       // place in the window
        float left = 0.0f, right = 0.0f, speed = 0.0f;      // gains; frames per sample at the note's pitch when it began
        float pitch = 1.0f;                                 // its own share of the pitch
        int copy = 0;                                       // of the unison
        std::uint32_t id = 0;                               // for pictures
    };
    void spawn (const Chunk&, const SampleData&, const Unison&, Random&, float t, int wait, float window) noexcept;
    float together (const Chunk&, const SampleData&, int copies, int ahead) const noexcept;

    double rate = 48000.0, wait = 0.0;
    std::array<double, kMaxUnison> clock {};                // frames: where in the period of the recording each copy is now
    // what brings the sum to its level: straight lines from one look at the grains to the next
    float power = 1.0f, gain = 1.0f, gainStep = 0.0f;
    int untilLook = 0;
    InStep inStep;
    std::array<Grain, kGrains> grains;
    int turn = 0, faded = 0, frames = 1, usual = 1;         // the copy whose turn it is; how many grains the settings let sound at once
    std::uint32_t born = 0;                                 // grains so far
};

//==============================================================================
class SampleVoice
{
public:
    void prepare (double rate);
    void start (const Chunk&, const SampleData&, const Unison&, Random&) noexcept;
    void render (const Chunk&, const SampleData&, const Unison&, float* left, float* right) noexcept;
    /** Loop, ends or direction were changed: keeps the place where that makes sense. */
    void replan (const Chunk&, const SampleData&) noexcept;
    bool isFinished() const noexcept { return finished; }
    float getPlace() const noexcept { return shown; }
private:
    double rate = 48000.0;
    /** Places are counted along the way it plays: 0 = the first frame, or the last one in reverse. */
    struct Way
    {
        double from = 0.0, to = 0.0, loopFrom = 0.0, loopTo = 0.0, last = 0.0;  // last = the frame at place 0 in reverse
        double cross = 0.0;                                 // length of the crossfade where the loop closes
        Loop loop = Loop::off;
        bool reverse = false, crossAfter = false;           // crossfade behind the seam instead of before it
        double frame (double place) const noexcept { return reverse ? last - place : place; }
    };
    Way planWay (const Settings::Source&, float position, const SampleData&) const noexcept;
    template <bool stereo> bool copy (const Chunk&, const SampleData&, int u, double stepTo, float toLeft, float toRight, float* left, float* right) noexcept;

    Way way;
    std::array<double, kMaxUnison> at {}, step {};
    std::array<bool, kMaxUnison> looped {};
    std::array<float, kMaxUnison> gainLeft {}, gainRight {};
    bool finished = true, fadeIn = false;
    int age = 0;
    float slope = 0.0f, lastShift = 0.0f;                   // FM: how fast it moves the place, cycles per sample
    float level = 1.0f, shown = 0.0f, startedAt = 0.0f;
    InStep inStep;
};

} // namespace stsynth::source
