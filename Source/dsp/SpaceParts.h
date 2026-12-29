#pragma once
#include "FxParts.h"

#include <complex>
#include <cstring>

/*  What the reverb (Space.cpp) is made of. Everything here runs at the reverb's own rate, a cell at a time: n is a multiple of four and at
    most kCell, and rows of samples have room for kRow. */

namespace stsynth::fx
{
using sd::Float4;
using sd::four;
using sd::load4;
using sd::store4;
constexpr int kRow = kCell + 4;
/** Four different ones. (Not every compiler can fill a vector in braces.) */
inline Float4 four (float a, float b, float c, float d) noexcept { const float x[] = { a, b, c, d }; return load4 (x); }

/** Random numbers that are the same every time. */
struct Dice
{
    std::uint32_t s = 1;
    explicit Dice (std::uint32_t seed = 1) noexcept : s (seed * 2654435761u + 12345u) { if (s == 0) s = 1; }
    float next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }     // [0, 1)
    float both() noexcept { return 2.0f * next() - 1.0f; }
};

/** Delay lines that are written side by side. The first samples of each are kept once more behind its end, so that a cell is read and
    written without looking at the wrap. */
class Lanes
{
public:
    static constexpr int kGuard = kCell + 16;
    void prepare (const std::vector<int>& longest)
    {
        lanes.clear();
        size_t total = 0;
        for (int l : longest)
        {
            lanes.push_back ({ total, l + 2 * kGuard, 0 });
            total += (size_t) (l + 3 * kGuard);
        }
        data = std::vector<float> (total, 0.0f);
        clear();
    }
    /** What was written before counts as silence from now on. */
    void clear() noexcept
    {
        written = 0;
        for (auto& l : lanes)
        {
            l.at = 0;
            std::fill_n (data.data() + l.start + (size_t) (l.size - kGuard), 2 * kGuard, 0.0f);
        }
    }
    /** A cell and a few samples more, from `delay` samples before the start of this cell. */
    const float* read (int lane, int delay) const noexcept
    {
        static constexpr float none[2 * kGuard] {};
        const auto& l = lanes[(size_t) lane];
        if (delay >= written + kGuard) return none;
        const int p = l.at - delay;
        return data.data() + l.start + (size_t) (p < 0 ? p + l.size : p);
    }
    void write (int lane, const float* x, int n) noexcept
    {
        const auto& l = lanes[(size_t) lane];
        float* d = data.data() + l.start;
        std::memcpy (d + l.at, x, (size_t) n * sizeof (float));
        if (l.at < kGuard)       std::copy_n (d + l.at, std::min (n, kGuard - l.at), d + l.size + l.at);
        if (l.at + n > l.size)   std::copy_n (d + l.size, l.at + n - l.size, d);
    }
    void advance (int n) noexcept
    {
        for (auto& l : lanes) if ((l.at += n) >= l.size) l.at -= l.size;
        written = std::min (written + n, 1 << 30);
    }
private:
    struct Lane { size_t start; int size, at; };
    std::vector<Lane> lanes;
    std::vector<float> data;
    int written = 0;                                            // samples since the last clear()
};

/** An allpass whose delay is a lane, longer than a cell. */
inline void smear (Lanes& lanes, int lane, int delay, float gain, float* x, int n) noexcept
{
    const float* d = lanes.read (lane, delay);
    alignas (16) float w[kRow];
    const Float4 g = four (gain);
    for (int s = 0; s < n; s += 4)
    {
        const Float4 old = load4 (d + s), v = load4 (x + s) - g * old;
        store4 (w + s, v);
        store4 (x + s, g * v + old);
    }
    lanes.write (lane, w, n);
}

/** Movements that never repeat, about -1..1, one per lane: a smooth line through points that are drawn as it goes. */
template <int N>
class Drift
{
public:
    /** rate: points per second, about; every lane has its own. */
    void start (std::uint32_t seed, float rate, double cellSeconds) noexcept
    {
        dice = Dice (seed);
        for (size_t i = 0; i < N; ++i)
        {
            a[i] = dice.both(); b[i] = dice.both(); c[i] = dice.both(); d[i] = dice.both();
            at[i] = dice.next();
            pace[i] = (float) (rate * cellSeconds) * (0.7f + 0.6f * dice.next());
        }
        look();
    }
    void step() noexcept
    {
        for (size_t i = 0; i < N; ++i)
            if ((at[i] += pace[i]) >= 1.0f)
            {
                at[i] -= std::floor (at[i]);
                a[i] = b[i]; b[i] = c[i]; c[i] = d[i]; d[i] = dice.both();
            }
        look();
    }
    std::array<float, N> now {};
private:
    void look() noexcept
    {
        for (size_t i = 0; i < N; ++i)
        {
            const float t = at[i], c1 = 0.5f * (c[i] - a[i]), c2 = a[i] - 2.5f * b[i] + 2.0f * c[i] - 0.5f * d[i], c3 = 0.5f * (d[i] - a[i]) + 1.5f * (b[i] - c[i]);
            now[i] = ((c3 * t + c2) * t + c1) * t + b[i];
        }
    }
    std::array<float, N> a {}, b {}, c {}, d {}, at {}, pace {};
    Dice dice;
};

/** Second-order high- and low-pass for four signals at once, each with its own corner; may move while it plays. */
struct Slope
{
    Float4 k = four (1.414f), a1 = four (1.0f), a2 = four (0.0f), a3 = four (0.0f), s1 = four (0.0f), s2 = four (0.0f);
    void reset() noexcept { s1 = s2 = four (0.0f); }
    void set (std::array<float, 4> hz, float q, double rate) noexcept
    {
        float x[3][4];
        for (size_t i = 0; i < 4; ++i)
        {
            const double g = std::tan (sd::kPi * std::min ((double) hz[i], 0.45 * rate) / rate), a = 1.0 / (1.0 + g * (g + 1.0 / q));
            x[0][i] = (float) a; x[1][i] = (float) (g * a); x[2][i] = (float) (g * g * a);
        }
        k = four (1.0f / q); a1 = load4 (x[0]); a2 = load4 (x[1]); a3 = load4 (x[2]);
    }
    void set (float hz, float q, double rate) noexcept { set ({ hz, hz, hz, hz }, q, rate); }
    Float4 low (Float4 x) noexcept
    {
        const Float4 v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = v1 + v1 - s1;
        s2 = v2 + v2 - s2;
        band = v1;
        return v2;
    }
    Float4 high (Float4 x) noexcept { const Float4 l = low (x); return x - k * band - l; }
private:
    Float4 band = four (0.0f);
};

/** A straight line that bends over near `limit` and never gets past it. */
struct Bend
{
    Float4 in, out;
    explicit Bend (float limit) noexcept : in (four (1.0f / limit)), out (four (limit)) {}
    Float4 operator() (Float4 x) const noexcept
    {
        const Float4 u = sd::larger (four (-1.5f), sd::smaller (four (1.5f), x * in));
        return out * (u - four (4.0f / 27.0f) * u * u * u);
    }
};

/** n samples of a lane, read at a place between its samples that moves from `from` to `to` samples back: a cubic through four of them. */
inline void readBetween (const Lanes& lanes, int lane, double from, double to, float* x, int n) noexcept
{
    const Float4 half = four (0.5f), two = four (2.0f), twoAndHalf = four (2.5f), oneAndHalf = four (1.5f);
    const int whole = (int) from;
    const float start = (float) (from - whole), step = (float) ((to - from) / n);
    for (int s = 0; s < n; s += 4)
    {
        const float f0 = start + step * (float) (s + 1), f3 = f0 + 3.0f * step;
        const float k = std::floor (f0);
        if (juce::exactlyEqual (k, std::floor (f3)))
        {
            const float* p = lanes.read (lane, whole + (int) k + 2) + s;
            const Float4 f = four (f0, f0 + step, f0 + 2.0f * step, f3) - four (k);
            const Float4 a = load4 (p + 3), b = load4 (p + 2), c = load4 (p + 1), d = load4 (p);
            const Float4 c1 = half * (c - a), c2 = a - twoAndHalf * b + two * c - half * d, c3 = half * (d - a) + oneAndHalf * (b - c);
            store4 (x + s, ((c3 * f + c2) * f + c1) * f + b);
        }
        else
            for (int j = s; j < s + 4; ++j)
            {
                const float at = start + step * (float) (j + 1), m = std::floor (at), f = at - m;
                const float* p = lanes.read (lane, whole + (int) m + 2) + j;
                const float a = p[3], b = p[2], c = p[1], d = p[0];
                const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
                x[j] = ((c3 * f + c2) * f + c1) * f + b;
            }
    }
}

/** Every one of N rows (a power of two) into all of them; with the energy kept once the sums are divided by the root of N. */
template <int N>
inline void spread (Float4* z) noexcept
{
    for (int h = 1; h < N; h <<= 1)
        for (int i = 0; i < N; i += h << 1)
            for (int j = i; j < i + h; ++j)
            {
                const Float4 a = z[j], b = z[j + h];
                z[j] = a + b;
                z[j + h] = a - b;
            }
}
inline float spreadSign (int row, int column) noexcept { return (std::popcount ((unsigned) (row & column)) & 1) ? -1.0f : 1.0f; }

} // namespace stsynth::fx
