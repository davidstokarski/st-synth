#include "BlendMath.h"

namespace stsynth::blend
{
namespace
{
    inline float squared (float x) noexcept { return x * x; }
    inline float distanceSquared (MapPoint a, MapPoint b) noexcept { return squared (a.x - b.x) + squared (a.y - b.y); }
    /** 0..1, leaving 0 with the fourth power: its root, which is the gain, still has neither kink nor sudden bend. */
    inline float fade (float x) noexcept { x = juce::jlimit (0.0f, 1.0f, x); return x * x * x * x * (35.0f + x * (-84.0f + x * (70.0f - 20.0f * x))); }

    /** How much each source counts among the two nearest: 1 for those, 0 for the rest, changing over a strip around the lines where two
        are equally far away. Built from squared distances only, which have no kinks anywhere. */
    void keepNearestTwo (const Peaks& peaks, unsigned audible, float focus, const std::array<float, kNumSources>& d2, std::array<float, kNumSources>& w) noexcept
    {
        const float strip = 0.14f - 0.07f * focus;                      // half its width, 1 = the window
        for (size_t i = 0; i < (size_t) kNumSources; ++i)
        {
            if (! ((audible >> i) & 1u)) continue;
            float nearer = 0.0f;                                        // how many are nearer than this one
            for (size_t j = 0; j < (size_t) kNumSources; ++j)
            {
                if (j == i || ! ((audible >> j) & 1u)) continue;
                const float apart = std::sqrt (distanceSquared (peaks[i], peaks[j]));
                nearer += fade (0.5f + 0.5f * (d2[i] - d2[j]) / (2.0f * juce::jmax (0.02f, apart) * strip));
            }
            w[i] *= fade (2.0f - nearer);                               // second: 1, third: 0
        }
    }
}

std::array<float, kNumSources> gains (BlendMode mode, const Peaks& peaks, unsigned audible, MapPoint at, float focus) noexcept
{
    std::array<float, kNumSources> w {};
    audible &= (1u << kNumSources) - 1u;
    if (audible == 0) return w;
    focus = juce::jlimit (0.0f, 1.0f, focus);

    if (mode == BlendMode::vector)
    {
        // equal power across both directions; focus makes the way between the corners steeper
        constexpr float floor = 1.0e-9f;                                // which of the sources that are left leads where the others are alone
        auto share = [steep = 1.0f + 3.0f * focus] (float x, float& left, float& right)
        {
            x = juce::jlimit (0.0f, 1.0f, x);
            const float a = std::pow (x, steep), b = std::pow (1.0f - x, steep);
            const float angle = juce::MathConstants<float>::halfPi * a / (a + b);
            right = squared (std::sin (angle)) + floor;
            left = squared (std::cos (angle)) + floor;
        };
        float left, right, top, bottom;
        share (at.x, left, right);
        share (at.y, top, bottom);
        w = { left * top, right * top, right * bottom, left * bottom };
    }
    else
    {
        // Power falls with (distance squared + r squared) ^ -p. Without r only the nearest source sounds on its peak.
        const float r = 0.45f * (1.0f - focus) + 0.003f, p = 1.0f + 2.0f * focus * focus;
        std::array<float, kNumSources> d2 {};
        float nearest = 1.0e9f;
        for (size_t i = 0; i < (size_t) kNumSources; ++i)
            if ((audible >> i) & 1u) nearest = juce::jmin (nearest, d2[i] = distanceSquared (peaks[i], at));
        for (size_t i = 0; i < (size_t) kNumSources; ++i)
            if ((audible >> i) & 1u) w[i] = std::pow ((nearest + r * r) / (d2[i] + r * r), p);
        if (mode == BlendMode::morph) keepNearestTwo (peaks, audible, focus, d2, w);
    }

    float sum = 0.0f;
    for (size_t i = 0; i < (size_t) kNumSources; ++i) { if (! ((audible >> i) & 1u)) w[i] = 0.0f; sum += w[i]; }
    sum = 1.0f / sum;
    for (auto& g : w) g = std::sqrt (g * sum);
    return w;
}

//==============================================================================
namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    constexpr int kNodes = 5;       // Gauss-Legendre on 0..1
    constexpr float node[kNodes]   = { 0.0469100770f, 0.2307653449f, 0.5f, 0.7692346551f, 0.9530899230f };
    constexpr float weight[kNodes] = { 0.1184634425f, 0.2393143352f, 0.2844444444f, 0.2393143352f, 0.1184634425f };

    /** A closed curve of cubics through the points. */
    struct Curve
    {
        using Row = std::array<float, kMaxPathPoints>;
        Row ax, ay, bx, by, cx, cy, length;     // p + a t + b t^2 + c t^3
        int count;

        Curve (const PathData& p, float smooth) noexcept : count (juce::jlimit (0, kMaxPathPoints, p.count))
        {
            const auto n = (size_t) count;
            Row dx, dy, step, tx, ty;
            for (size_t i = 0; i < n; ++i)
            {
                const auto& a = p.points[i]; const auto& b = p.points[i + 1 < n ? i + 1 : 0];
                dx[i] = b.x - a.x; dy[i] = b.y - a.y;
            }
            // centripetal: steps in time go with the root of the distance, so close points make no loops
            for (size_t i = 0; i < n; ++i) step[i] = std::sqrt (std::sqrt (dx[i] * dx[i] + dy[i] * dy[i]) + 1.0e-7f);
            for (size_t i = 0; i < n; ++i)
            {
                const size_t b = i > 0 ? i - 1 : n - 1;
                const float before = 1.0f / step[b], after = 1.0f / step[i], both = 1.0f / (step[b] + step[i]);
                tx[i] = dx[b] * (before - both) + dx[i] * (after - both);
                ty[i] = dy[b] * (before - both) + dy[i] * (after - both);
            }
            for (size_t i = 0; i < n; ++i)
            {
                const size_t e = i + 1 < n ? i + 1 : 0;
                const float sx = dx[i] + smooth * (step[i] * tx[i] - dx[i]), ex = dx[i] + smooth * (step[i] * tx[e] - dx[i]);
                const float sy = dy[i] + smooth * (step[i] * ty[i] - dy[i]), ey = dy[i] + smooth * (step[i] * ty[e] - dy[i]);
                ax[i] = sx; bx[i] = 3.0f * dx[i] - 2.0f * sx - ex; cx[i] = sx + ex - 2.0f * dx[i];
                ay[i] = sy; by[i] = 3.0f * dy[i] - 2.0f * sy - ey; cy[i] = sy + ey - 2.0f * dy[i];
                length[i] = 0.0f;
            }
            for (int k = 0; k < kNodes; ++k)
                for (size_t i = 0; i < n; ++i) length[i] += weight[k] * speed (i, node[k]);
        }
        float speed (size_t i, float t) const noexcept
        {
            const float x = ax[i] + t * (2.0f * bx[i] + 3.0f * t * cx[i]), y = ay[i] + t * (2.0f * by[i] + 3.0f * t * cy[i]);
            return std::sqrt (x * x + y * y);
        }
        float lengthTo (size_t i, float t) const noexcept
        {
            float s = 0.0f;
            for (int k = 0; k < kNodes; ++k) s += weight[k] * speed (i, t * node[k]);
            return s * t;
        }
    };

    MapPoint inside (float x, float y) noexcept { return { juce::jlimit (0.0f, 1.0f, x), juce::jlimit (0.0f, 1.0f, y) }; }

    MapPoint drawn (const PathData& path, float phase, float smooth) noexcept
    {
        // Most of the rounding comes early, at 60 % hardly a corner is left. Two points are a line there and back whatever `smooth` says.
        const float sharp = 1.0f - smooth;
        const Curve c (path, path.count > 2 ? 1.0f - sharp * sharp * sharp : 0.0f);
        float total = 0.0f;
        for (int i = 0; i < c.count; ++i) total += c.length[(size_t) i];
        if (! (total > 1.0e-5f)) return path.points[0];

        float rest = phase * total;
        size_t i = 0;
        while ((int) i + 1 < c.count && rest >= c.length[i]) rest -= c.length[i++];
        const float length = c.length[i];
        float t = 0.0f;
        if (length > 1.0e-7f)
        {
            rest = juce::jlimit (0.0f, length, rest);
            float lo = 0.0f, hi = 1.0f;
            t = rest / length;
            for (int k = 0; k < 6; ++k)
            {
                const float off = c.lengthTo (i, t) - rest;
                if (std::abs (off) < 1.0e-6f) break;
                (off > 0.0f ? hi : lo) = t;
                const float next = t - off / juce::jmax (1.0e-6f, c.speed (i, t));
                t = next > lo && next < hi ? next : 0.5f * (lo + hi);
            }
        }
        const auto& p = path.points[i];
        return inside (p.x + t * (c.ax[i] + t * (c.bx[i] + t * c.cx[i])), p.y + t * (c.ay[i] + t * (c.by[i] + t * c.cy[i])));
    }

    /** Distance of the points from the middle of the window. */
    float radiusOf (const PathData& p) noexcept
    {
        if (p.count <= 0) return 0.3f;
        float sum = 0.0f;
        for (int i = 0; i < juce::jmin (p.count, kMaxPathPoints); ++i) sum += distanceSquared (p.points[(size_t) i], {});
        return juce::jlimit (0.05f, 0.5f, std::sqrt (sum / (float) juce::jmin (p.count, kMaxPathPoints)));
    }

    /** Cubic B-spline through noise on whole numbers: no kink in speed or acceleration. */
    MapPoint noise (double at, std::uint64_t seed) noexcept
    {
        const double whole = std::floor (at);
        const float t = (float) (at - whole), u = 1.0f - t;
        const float w[4] = { u * u * u / 6.0f, (4.0f - 6.0f * t * t + 3.0f * t * t * t) / 6.0f, (4.0f - 6.0f * u * u + 3.0f * u * u * u) / 6.0f, t * t * t / 6.0f };
        MapPoint p { 0.0f, 0.0f };
        for (int k = 0; k < 4; ++k)
        {
            auto h = (std::uint64_t) ((std::int64_t) whole + k) * 0x9e3779b97f4a7c15ull + seed;
            h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ull;
            h = (h ^ (h >> 27)) * 0x94d049bb133111ebull;
            h ^= h >> 31;
            p.x += w[k] * ((float) (std::int32_t) (std::uint32_t) h * (1.0f / 2147483648.0f));
            p.y += w[k] * ((float) (std::int32_t) (std::uint32_t) (h >> 32) * (1.0f / 2147483648.0f));
        }
        return p;
    }
}

MapPoint along (PathType type, const PathData& path, double phase, float smooth, std::uint32_t seed) noexcept
{
    if (! std::isfinite (phase)) phase = 0.0;
    if (type == PathType::wander)
    {
        // about two changes of mind in a round, with something quicker and smaller on top
        const auto s = ((std::uint64_t) seed + 1u) * 0xd1342543de82ef95ull;
        phase = juce::jlimit (-1.0e12, 1.0e12, phase);
        const auto a = noise (phase * 2.0, s), b = noise (phase * 5.0, ~s);
        auto place = [] (float v) { return 0.5f + 0.5f * v / std::sqrt (1.0f + v * v); };
        return { place (1.7f * a.x + 0.5f * b.x), place (1.7f * a.y + 0.5f * b.y) };
    }

    const auto turn = (float) (phase - std::floor (phase));
    if (type == PathType::circle)
    {
        const float r = radiusOf (path), a = twoPi * turn;              // from the top, clockwise
        return { 0.5f + r * std::sin (a), 0.5f - r * std::cos (a) };
    }
    if (type == PathType::eight)
    {
        // x = sin a, y = 0.6 sin 2a, with a bent so that the speed stays within 6 %
        const float a = twoPi * turn, s2 = std::sin (2.0f * a), c2 = 2.0f * std::cos (2.0f * a);
        const float s4 = c2 * s2, s6 = c2 * s4 - s2, s8 = c2 * s6 - s4, s10 = c2 * s8 - s6;
        const float b = a - 0.10256f * s2 - 0.06397f * s4 + 0.0269f * s6 + 0.00486f * s8 - 0.00855f * s10;
        const float r = radiusOf (path);
        return { 0.5f + r * std::sin (b), 0.5f - 0.6f * r * std::sin (2.0f * b) };
    }
    if (path.count <= 0) return {};
    if (type != PathType::drawn || path.count == 1) return path.points[0];
    return drawn (path, turn, juce::jlimit (0.0f, 1.0f, smooth));
}
}
