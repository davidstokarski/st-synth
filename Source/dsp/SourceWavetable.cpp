#include "SourceParts.h"

/*  Wavetables. All copies of a voice read one cycle that is made for them: frames and levels mixed, and with a warp, bent, driven,
    taken apart by a transform and put together again without whatever would fold back. So a hard sync or a drive is as clean as a
    plain table, and sixteen copies cost sixteen reads. While something moves, a new cycle is made about 1500 times a second (750
    with a warp) and the reader fades from one to the next. */

namespace stsynth::source
{
namespace
{
    constexpr int kPoints = Wavetable::kSize, kHalf = kPoints / 2;

    bool bendsPhase (Warp w) noexcept { return w >= Warp::bend && w <= Warp::fold; }
    bool startsOver (Warp w) noexcept { return w == Warp::sync || w == Warp::fold; }

    /** A sum of squares, four times four side by side: in one row every step would wait for the last. */
    struct Power
    {
        static constexpr int kStep = 16;
        Float4 lanes[4] { four (0.0f), four (0.0f), four (0.0f), four (0.0f) };
        void add (int lane, Float4 x) noexcept { lanes[lane] += x * x; }
        float total() const noexcept { return sum ((lanes[0] + lanes[1]) + (lanes[2] + lanes[3])); }
    };
    template <int count> void mixed (const float* const* in, const float* weight, float* out) noexcept
    {
        Float4 w[count];
        for (int k = 0; k < count; ++k) w[k] = four (weight[k]);
        for (int i = 0; i < kPoints; i += 4)
        {
            Float4 y = w[0] * load4 (in[0] + i);
            for (int k = 1; k < count; ++k) y += w[k] * load4 (in[k] + i);
            store4 (out + i, y);
        }
    }
    /** Of the harmonics from .. to - 1. */
    float powerOf (const float* re, const float* im, int from, int to) noexcept
    {
        Power power;
        int h = from;
        for (; h + 8 <= to; h += 8) for (int j = 0; j < 2; ++j) { power.add (2 * j, load4 (re + h + 4 * j)); power.add (2 * j + 1, load4 (im + h + 4 * j)); }
        float rest = 0.0f;
        for (; h < to; ++h) rest += re[h] * re[h] + im[h] * im[h];
        return power.total() + rest;
    }
    /** The table at a position, `share` of the way from a level to the next. `reference`: about the rms with all harmonics. */
    void mix (const Wavetable& t, float position, int level, float share, float* out, float& reference) noexcept
    {
        const float f = juce::jlimit (0.0f, 1.0f, position) * (float) (t.numFrames - 1);
        const int a = juce::jlimit (0, juce::jmax (0, t.numFrames - 2), (int) f), b = juce::jmin (t.numFrames - 1, a + 1), above = juce::jmin (Wavetable::kLevels - 1, level + 1);
        const float u = b > a ? f - (float) a : 0.0f;
        reference = t.rms[(size_t) a] + (t.rms[(size_t) b] - t.rms[(size_t) a]) * u;
        const float* in[4];
        float w[4];
        int n = 0;
        auto add = [&] (int frame, int lv, float weight) { if (weight > 0.0f) { in[n] = t.cycle (frame, lv); w[n++] = weight; } };
        add (a, level, (1.0f - u) * (1.0f - share));
        add (b, level, u * (1.0f - share));
        add (a, above, (1.0f - u) * share);
        add (b, above, u * share);
        switch (n) { case 1: mixed<1> (in, w, out); break; case 2: mixed<2> (in, w, out); break; case 3: mixed<3> (in, w, out); break; default: mixed<4> (in, w, out); break; }
    }

    /** The place in the cycle that is played at `x` (0..1) instead of it, for the points from `first` on. `edge`: how much of the cycle a turn
        may take. */
    void bendPhase (Warp w, float a, float edge, float* x, int first) noexcept
    {
        if (w == Warp::bend)                        // drawn together around the middle, slow at the ends: up to 16 times as fast there
        {
            const float k = quickExp (a * 2.7725887f);
            for (int i = first; i < kPoints; ++i)
            {
                const float p = x[i], q = p < 0.5f ? p + p : 2.0f - (p + p), y = 0.5f * q / (q + k * (1.0f - q));
                x[i] = p < 0.5f ? y : 1.0f - y;
            }
        }
        else if (w == Warp::sync)                   // starts over up to 8 times
        {
            const float r = quickExp (a * 2.0794415f);
            for (int i = first; i < kPoints; ++i) { const float y = x[i] * r; x[i] = y - (float) (int) y; }
        }
        else if (w == Warp::mirror)                 // forwards, then backwards; at the end half and half
        {
            const float m = juce::jmin (0.99999f, 1.0f - 0.5f * a), up = 1.0f / m, down = 1.0f / (1.0f - m);
            for (int i = first; i < kPoints; ++i) x[i] = x[i] < m ? x[i] * up : (1.0f - x[i]) * down;
        }
        else if (w == Warp::squeeze)                // the cycle in the first part, rest after it
        {
            const float r = 1.0f / (1.0f - 0.94f * a);
            for (int i = first; i < kPoints; ++i) { const float y = x[i] * r; x[i] = y < 1.0f ? y : 0.0f; }
        }
        else if (w == Warp::quantise)               // 48 steps down to 2
        {
            const float steps = quickExp (3.8712010f - 3.1780538f * a), size = 1.0f / steps, wet = juce::jmin (1.0f, a * 25.0f);
            for (int i = first; i < kPoints; ++i) { const float y = juce::jmin (0.99999f, ((float) (int) (x[i] * steps) + 0.5f) * size); x[i] += wet * (y - x[i]); }
        }
        else if (w == Warp::fold)                   // runs on and is thrown back at the ends of the cycle, up to 5 times, in small bows
        {
            const float r = quickExp (a * 1.6094379f), c = juce::jlimit (1.0e-4f, 0.25f, edge * juce::jmin (r, 12.0f * (r - 1.0f))), bow = 0.5f / c;
            for (int i = first; i < kPoints; ++i)
            {
                const float y = 0.5f * x[i] * r, z = 2.0f * (y - (float) (int) y), p = z > 1.0f ? 2.0f - z : z, q = 1.0f - p;
                x[i] = q < c && r > 1.0f ? 1.0f - 0.5f * c - bow * q * q : p < c && y > 0.5f ? 0.5f * c + bow * p * p : p;
            }
        }
    }
    /** Where a cycle that starts over would have been just before its start: the same bends for points that lie before 0. The first bend that
        starts over runs on evenly there. */
    void bendEarly (const Warp (&warp)[2], const float (&amount)[2], float edge, float* x, int first) noexcept
    {
        bool before = true;                         // x is still counted from the start, below 0
        for (int slot = 1; slot >= 0; --slot)
        {
            const Warp w = warp[slot];
            if (amount[slot] <= 0.0f || ! bendsPhase (w)) continue;
            if (before && startsOver (w))
            {
                const float r = quickExp (amount[slot] * (w == Warp::sync ? 2.0794415f : 1.6094379f));
                for (int i = first; i < kPoints; ++i) { const float y = x[i] * r; x[i] = y - std::floor (y); }
                before = false;
                continue;
            }
            if (before) for (int i = first; i < kPoints; ++i) x[i] += 1.0f;
            bendPhase (w, amount[slot], edge, x, first);
            if (w == Warp::mirror || w == Warp::squeeze) before = false;            // these end where they begin
            if (before) for (int i = first; i < kPoints; ++i) x[i] -= 1.0f;
        }
    }
    /** The cycle at the places x (0..1): points `first` to kPoints, a multiple of four. */
    void readAt (const float* in, const float* x, int first, float* out) noexcept
    {
        for (int i = first; i < kPoints; i += 4)
        {
            int k[4];
            const Float4 u = split (load4 (x + i) * four ((float) kPoints) + four ((float) (kPoints - 1)), k);
            auto from = [&] (int j) { return load4 (in + (k[j] & (kPoints - 1))); };
            Float4 a = from (0), b = from (1), c = from (2), d = from (3);
            transpose (a, b, c, d);
            store4 (out + i, b + four (0.5f) * u * (c - a + u * (four (2.0f) * a - four (5.0f) * b + four (4.0f) * c - d + u * (four (3.0f) * (b - c) + d - a))));
        }
    }
    /** What the two warps make of a cycle at a pitch. Memoryless ones only: bends of the phase and drive, in the order they stand. */
    void warpCycle (const float* in, const Warp (&warp)[2], const float (&amount)[2], float hz, float* out) noexcept
    {
        alignas (16) float x[kPoints];
        const float edge = juce::jmin (0.15f, hz * kEdgeSeconds);
        for (int i = 0; i < kPoints; ++i) x[i] = (float) i * (1.0f / (float) kPoints);
        for (int slot = 1; slot >= 0; --slot) if (amount[slot] > 0.0f) bendPhase (warp[slot], amount[slot], edge, x, 0);     // the second bends what the first has made
        readAt (in, x, 0, out);
        if ((startsOver (warp[0]) && amount[0] > 0.0f) || (startsOver (warp[1]) && amount[1] > 0.0f))
        {
            // before the cycle starts over, what is about to start comes in: the same bends a cycle earlier
            const int first = (kPoints - juce::jmax (8, (int) (edge * (float) kPoints))) & ~3;
            for (int i = first; i < kPoints; ++i) x[i] = (float) (i - kPoints) * (1.0f / (float) kPoints);
            alignas (16) float early[kPoints];
            bendEarly (warp, amount, edge, x, first);
            readAt (in, x, first, early);
            const float per = 1.0f / (float) (kPoints - first);
            for (int i = first; i < kPoints; ++i) { const float t = (float) (i - first) * per; out[i] += t * t * (3.0f - 2.0f * t) * (early[i] - out[i]); }
        }
        for (int slot = 0; slot < 2; ++slot)
        {
            if (warp[slot] != Warp::drive || amount[slot] <= 0.0f) continue;
            const auto& curve = driveCurve();
            const float push = drivePush (amount[slot]), soft = juce::jmin (1.0f, amount[slot] * 20.0f);
            float before = 1.0e-9f, after = 1.0e-9f;
            for (int i = 0; i < kPoints; ++i)
            {
                const float y = curve.at (kSteady * 2.0f * push * out[i]);
                before += out[i] * out[i];
                after += y * y;
                x[i] = y;
            }
            const float hold = std::sqrt (before / after);
            for (int i = 0; i < kPoints; ++i) out[i] += soft * (hold * x[i] - out[i]);
        }
    }
    /** Level (whole part) and share of the next one for a table whose harmonics from `harmonics` on must not sound. */
    float levelPlace (float harmonics) noexcept
    {
        int level = 1;
        float top = 512.0f;
        while (top > harmonics && level < Wavetable::kLevels - 1) { top *= 0.5f; ++level; }
        return (float) level + (level < Wavetable::kLevels - 1 ? juce::jlimit (0.0f, 0.999f, 1.0f - (harmonics / top - 1.0f) * 5.0f) : 0.0f);
    }
    bool isWarped (const CycleShape& s) noexcept
    {
        for (int k = 0; k < 2; ++k) if ((bendsPhase (s.warp[k]) || s.warp[k] == Warp::drive) && s.amount[k] > 0.0f) return true;
        return false;
    }
    bool needsTransform (const CycleShape& s) noexcept { return s.harmonics > 1024.0f || isWarped (s); }

    /** One copy over n samples (a multiple of four is read, n are written). `next`: fade to it, from `fade` in steps of `fadeStep`. */
    struct Reader
    {
        const Cycle* cycle; const Cycle* next;
        float fade, fadeStep;
        const std::uint32_t* shift;
        std::uint32_t phase, step, bend;
        float left, leftStep, right, rightStep;

        /** curve4 reads after its second point: one point back. */
        static Phase4 back (const Cycle& c) noexcept { const std::uint32_t b = 0u - (1u << (32 - c.bits)); return phases (b, b, b, b); }
        static Float4 at (const Cycle& c, Phase4 p) noexcept
        {
            int k[4];
            const Float4 f = split (p, c.bits, k);
            const float* t = c.points.data();
            Float4 a = load4 (t + k[0]), b = load4 (t + k[1]), d = load4 (t + k[2]), e = load4 (t + k[3]);
            transpose (a, b, d, e);
            return curve4 (a, b, d, e, f);
        }
        template <bool fading, bool shifted> void run (float* l, float* r, int n) const noexcept
        {
            Phase4 p = phases (phase, phase + step, phase + 2 * step + bend, phase + 3 * step + 3 * bend);
            Phase4 s = phases (4 * step + 6 * bend, 4 * step + 10 * bend, 4 * step + 14 * bend, 4 * step + 18 * bend);
            const Phase4 s2 = phases (16 * bend, 16 * bend, 16 * bend, 16 * bend);
            const Phase4 back1 = back (*cycle), back2 = back (*next);
            const float count[4] = { 0.0f, 1.0f, 2.0f, 3.0f };
            const Float4 ramp = load4 (count);
            const float all = fading ? 1.0f : cycle->gain;
            Float4 gl = four (all * left) + ramp * four (all * leftStep), gr = four (all * right) + ramp * four (all * rightStep), f = four (fade) + ramp * four (fadeStep);
            const Float4 gl4 = four (4.0f * all * leftStep), gr4 = four (4.0f * all * rightStep), f4 = four (4.0f * fadeStep), gain1 = four (cycle->gain), gain2 = four (next->gain);
            for (int i = 0; i < n; i += 4)
            {
                Phase4 q = p;
                if constexpr (shifted) q = q + loadPhases (shift + i);
                Float4 y = at (*cycle, q + back1);
                if constexpr (fading) { y = y * gain1; y += (at (*next, q + back2) * gain2 - y) * f; f += f4; }
                const Float4 yl = y * gl, yr = y * gr;
                if (i + 4 <= n) { store4 (l + i, load4 (l + i) + yl); store4 (r + i, load4 (r + i) + yr); }
                else for (int j = 0; i + j < n; ++j) { l[i + j] += lane (yl, j); r[i + j] += lane (yr, j); }
                p = p + s;
                s = s + s2;
                gl += gl4;
                gr += gr4;
            }
        }
    };
}

//==============================================================================
bool WavetableVoice::drivesInside (const Warp (&w)[2], int slot) noexcept
{
    auto isOutside = [] (Warp x) { return x == Warp::lowCut || x == Warp::highCut || x == Warp::crush || x >= Warp::ringA; };
    return w[slot] == Warp::drive && (slot == 0 || ! isOutside (w[0]));
}

void WavetableVoice::prepare (double rate, Workbench& b)
{
    bench = &b;
    tickLength = 16;
    while (tickLength < 1024 && (double) tickLength * 1500.0 < 0.9 * rate) tickLength *= 2;
    fresh = true;
}

void WavetableVoice::start (const Chunk& c, const Wavetable&, const Unison& unison, Random& random) noexcept
{
    std::array<float, kMaxUnison> cycles1 {};
    const float late = c.drift > 0.0f ? kStartsApart * c.drift * random.swing() : 0.0f;
    for (int u = 0; u < kMaxUnison; ++u)
    {
        cycles1[(size_t) u] = c.phase.to + late + c.fixed->randomPhase * random.unit();
        phase[(size_t) u] = toPhase (cycles1[(size_t) u]);
        step[(size_t) u] = c.hzTo / c.rate * unison.ratio (u, c.detune.to);
    }
    unison.weigh (c.blend.to, gainLeft.data(), gainRight.data());
    inStep.begin (cycles1.data(), gainLeft.data(), unison.count);
    for (int u = 0; u < unison.count; ++u) { gainLeft[(size_t) u] *= inStep.gain; gainRight[(size_t) u] *= inStep.gain; }
    slope = slopeSum = lastShift = 0.0f;
    left = 0;
    fading = false;
    fresh = true;
}

void WavetableVoice::build (Cycle& c, const Wavetable& t, const CycleShape& s) noexcept
{
    float reference = 1.0f;
    if (! needsTransform (s))
    {
        constexpr int kBeside = 2 * Rounding::kMostApart;
        alignas (16) float around[kBeside + kPoints + kBeside];
        float* const raw = around + kBeside;
        const float place = levelPlace (s.harmonics);
        mix (t, s.position, (int) place, place - (float) (int) place, raw, reference);
        rounding.aim (s.hz);
        const int d = rounding.apart;
        std::copy (raw + kPoints - 2 * d, raw + kPoints, raw - 2 * d);
        std::copy (raw, raw + 2 * d, raw + kPoints);
        const Float4 k0 = four (rounding.middle), k1 = four (rounding.inner), k2 = four (rounding.outer);
        float* out = c.points.data();
        Power power;
        for (int i = 0; i < kPoints; i += Power::kStep)
            for (int j = 0; j < 4; ++j)
            {
                const float* p = raw + i + 4 * j;
                const Float4 y = k0 * load4 (p) + k1 * (load4 (p - d) + load4 (p + d)) + k2 * (load4 (p - 2 * d) + load4 (p + 2 * d));
                store4 (out + i + 4 * j, y);
                power.add (j, y);
            }
        c.gain = juce::jmin (kMostGain, kSteady / juce::jmax (1.0e-6f, std::sqrt (power.total() / (float) kPoints), 0.35f * reference));
        for (int i = 0; i < 8; ++i) out[kPoints + i] = out[i];
        c.bits = 11;
        return;
    }

    alignas (16) float raw[kPoints + 8];
    mix (t, s.position, 0, 0.0f, raw, reference);
    for (int i = 0; i < 8; ++i) raw[kPoints + i] = raw[i];
    alignas (kTransformAlign) float re[kPoints], im[kPoints];                    // large enough for the transform of 4096
    if (isWarped (s))
    {
        alignas (16) float bent[kPoints];
        warpCycle (raw, s.warp, s.amount, s.hz, bent);
        bench->small.forwardUnscaled (bent, re, im);
    }
    else bench->small.forwardUnscaled (raw, re, im);
    re[0] = im[0] = 0.0f;

    // up to the first harmonic that must not sound, with a soft edge so that a glide has no steps
    const float edge = juce::jlimit (1.02f, 1024.0f, s.harmonics), soft = juce::jmax (1.0f, 0.84f * edge), perHarmonic = 1.0f / juce::jmax (0.001f, edge - soft);
    const int last = juce::jmin (kHalf - 1, (int) edge);
    c.bits = last > 512 ? 12 : 11;
    const int size = 1 << c.bits;
    const float all = powerOf (re, im, 0, kHalf);
    alignas (16) float share[kHalf];
    for (int h = 0; h <= last; ++h) { const float x = juce::jlimit (0.0f, 1.0f, ((float) h - soft) * perHarmonic); share[h] = 1.0f - x * x * (3.0f - 2.0f * x); }
    for (int h = 0; h <= last; ++h) { const float y = share[h] * topOf ((float) h * s.hz); re[h] *= y; im[h] *= y; }
    const float kept = powerOf (re, im, 0, last + 1);
    const float scale = bench->small.forwardScale() * 1.4142136f / (float) kPoints;               // sums of power -> rms
    const float rms = scale * std::sqrt (kept), full = scale * std::sqrt (all);
    auto& fft = c.bits == 12 ? bench->large : bench->small;
    const float gain = juce::jmin (kMostGain, kSteady / juce::jmax (1.0e-6f, rms, 0.35f * full)) * bench->small.forwardScale() * fft.inverseScale() * (float) (size / kPoints);
    for (int h = 0; h <= last; ++h) { const float y = gain * lift ((float) h / (float) size); re[h] *= y; im[h] *= y; }
    std::fill (re + last + 1, re + size / 2, 0.0f);
    std::fill (im + last + 1, im + size / 2, 0.0f);
    fft.inverseUnscaled (re, im, c.points.data());
    c.gain = 1.0f;
    for (int i = 0; i < 8; ++i) c.points[(size_t) (size + i)] = c.points[(size_t) i];
}

void WavetableVoice::tick (const Chunk& c, const Wavetable& table, const Unison& unison, float t) noexcept
{
    CycleShape want;
    want.position = c.position.at (t);
    for (int k = 0; k < 2; ++k)
        if (bendsPhase (c.warp[k]) || drivesInside (c.warp, k)) { want.warp[k] = c.warp[k]; want.amount[k] = c.amount[k].at (t); }
    // The highest copy decides. With FM the place moves faster still; most of what that would fold back is left out, not all of it,
    // because upper harmonics also throw their sidebands down to where they belong.
    const double hz = c.hzFrom + (c.hzTo - c.hzFrom) * (double) t, fastest = hz / c.rate * unison.highest (c.detune.at (t));
    want.hz = (float) hz;
    slope = slopeSum / (float) tickLength;
    slopeSum = 0.0f;
    want.harmonics = juce::jlimit (1.02f, 8192.0f, (float) (0.5 / (fastest + juce::jmin (7.0 * fastest, 0.5 * (double) slope))));

    const bool transform = needsTransform (want);
    bool changed = fresh || transform != needsTransform (built) || std::abs (want.position - built.position) * (float) table.numFrames > 1.0e-3f;
    changed = changed || std::abs (want.hz - built.hz) > 0.015f * built.hz;                      // 0.1 dB at the top
    for (int k = 0; k < 2; ++k) changed = changed || want.warp[k] != built.warp[k] || std::abs (want.amount[k] - built.amount[k]) > 1.0e-5f;
    if (! changed)
        changed = transform ? (juce::jmin (1100.0f, want.harmonics) < 0.98f * juce::jmin (1100.0f, built.harmonics) || juce::jmin (1100.0f, want.harmonics) > 1.06f * juce::jmin (1100.0f, built.harmonics))
                            : std::abs (levelPlace (want.harmonics) - levelPlace (built.harmonics)) > 0.01f;
    fading = false;
    left = tickLength;
    if (! changed) return;
    if (! fresh)
    {
        now ^= 1;
        fading = true;
        fade = 0.0f;
        if (transform) left *= 2;
        fadeStep = 1.0f / (float) left;
    }
    build (cycles[now], table, want);
    built = want;
    fresh = false;
}

void WavetableVoice::render (const Chunk& c, const Wavetable& table, const Unison& unison, float* l, float* r) noexcept
{
    const int n = c.n;
    const float perSample = 1.0f / (float) n;
    std::fill (l, l + n, 0.0f);
    std::fill (r, r + n, 0.0f);

    std::array<float, kMaxUnison> toLeft, toRight;
    unison.weigh (c.blend.to, toLeft.data(), toRight.data());
    const float level = inStep.after (c.hzTo / c.rate * n, unison.spread (c.detune.to, toLeft.data()));
    std::array<std::uint32_t, kMaxUnison> first, bend;
    const double slide = (double) (c.phase.to - c.phase.from) / n;                          // the phase knob
    for (int u = 0; u < unison.count; ++u)
    {
        const size_t k = (size_t) u;
        toLeft[k] *= level;
        toRight[k] *= level;
        const double to = c.hzTo / c.rate * unison.ratio (u, c.detune.to);
        first[k] = toPhase (step[k] + slide);
        bend[k] = (std::uint32_t) (std::int32_t) std::lrint ((to - step[k]) / n * 4294967296.0);
        step[k] = to;
    }
    std::uint32_t shift[kRoom];
    if (c.shift != nullptr)
        for (int i = 0; i < n + 3; ++i)
        {
            const float x = c.shift[juce::jmin (i, n - 1)], y = x - std::floor (x);
            shift[i] = (std::uint32_t) (std::int32_t) (y * 2147483520.0f) << 1;
        }

    for (int at = 0; at < n;)
    {
        if (left <= 0) tick (c, table, unison, (float) at * perSample);
        const int m = juce::jmin (n - at, left);
        for (int u = 0; u < unison.count; ++u)
        {
            const size_t k = (size_t) u;
            Reader reader;
            reader.cycle = &cycles[fading ? now ^ 1 : now];
            reader.next = &cycles[now];
            reader.fade = fade;
            reader.fadeStep = fadeStep;
            reader.shift = shift + at;
            reader.phase = phase[k];
            reader.step = first[k];
            reader.bend = bend[k];
            reader.leftStep = (toLeft[k] - gainLeft[k]) * perSample;
            reader.rightStep = (toRight[k] - gainRight[k]) * perSample;
            reader.left = gainLeft[k] + reader.leftStep * (float) at;
            reader.right = gainRight[k] + reader.rightStep * (float) at;
            if (c.shift != nullptr) { if (fading) reader.run<true, true> (l + at, r + at, m);  else reader.run<false, true> (l + at, r + at, m); }
            else                    { if (fading) reader.run<true, false> (l + at, r + at, m); else reader.run<false, false> (l + at, r + at, m); }
            const auto um = (std::uint32_t) m;
            phase[k] += um * first[k] + bend[k] * (um * (um - 1) / 2);
            first[k] += um * bend[k];
        }
        if (c.shift != nullptr)
            for (int i = at; i < at + m; ++i) { slopeSum += std::abs (c.shift[i] - lastShift); lastShift = c.shift[i]; }
        if (fading) fade += (float) m * fadeStep;
        left -= m;
        at += m;
    }
    gainLeft = toLeft;
    gainRight = toRight;
}

} // namespace stsynth::source

//==============================================================================
void stsynth::drawCycle (const Wavetable& table, float position, Warp warp1, float amount1, Warp warp2, float amount2, float* out, int n)
{
    using namespace source;
    if (n <= 0) return;
    if (table.numFrames <= 0) { std::fill (out, out + n, 0.0f); return; }
    std::vector<float> raw ((size_t) kPoints + 8), bent (raw.size()), re ((size_t) kHalf), im ((size_t) kHalf);
    const Warp warp[2] { warp1, warp2 };
    const float amount[2] { juce::jlimit (0.0f, 1.0f, amount1), juce::jlimit (0.0f, 1.0f, amount2) };
    float reference = 1.0f, before = 0.0f, after = 0.0f;
    mix (table, position, 0, 0.0f, raw.data(), reference);
    for (int i = 0; i < 8; ++i) raw[(size_t) (kPoints + i)] = raw[(size_t) i];
    for (int i = 0; i < kPoints; ++i) before = juce::jmax (before, std::abs (raw[(size_t) i]));
    warpCycle (raw.data(), warp, amount, kPictureHz, bent.data());

    // no DC, and the top and the cuts as they are for a low A: the picture does not know the key
    RealFft fft (11);
    fft.forward (bent.data(), re.data(), im.data());
    re[0] = im[0] = 0.0f;
    for (int h = 1; h < kHalf; ++h) { const float g = topOf (kPictureHz * (float) h); re[(size_t) h] *= g; im[(size_t) h] *= g; }
    for (int k = 0; k < 2; ++k)
        if ((warp[k] == Warp::lowCut || warp[k] == Warp::highCut) && amount[k] > 0.0f)
            for (int h = 1; h < kHalf; ++h)
            {
                const auto g = cutResponse (warp[k], amount[k], (double) kPictureHz * h);
                const std::complex<double> x (re[(size_t) h], im[(size_t) h]), y = x * g;
                re[(size_t) h] = (float) y.real();
                im[(size_t) h] = (float) y.imag();
            }
    fft.inverse (re.data(), im.data(), bent.data());
    for (int k = 0; k < 2; ++k)
        if (warp[k] == Warp::crush && amount[k] > 0.0f)
        {
            const float steps = juce::jmax (2.0f, crushRate (amount[k]) / kPictureHz), levels = crushLevels (amount[k]), wet = juce::jmin (1.0f, amount[k] * 20.0f);
            const auto dry = bent;
            for (int i = 0; i < kPoints; ++i)
            {
                const auto from = juce::jlimit (0, kPoints - 1, (int) (std::floor ((float) i * steps / (float) kPoints) * (float) kPoints / steps));
                const float held = std::round (dry[(size_t) from] * 0.5f * levels) / levels * 2.0f;
                bent[(size_t) i] += wet * (held - bent[(size_t) i]);
            }
        }
    for (int i = 0; i < kPoints; ++i) after = juce::jmax (after, std::abs (bent[(size_t) i]));
    // as high as the cycle was, unless a cut has taken it away
    const bool cut = warp1 == Warp::lowCut || warp1 == Warp::highCut || warp2 == Warp::lowCut || warp2 == Warp::highCut;
    const float gain = after > 1.0e-6f ? (cut ? juce::jmin (1.0f, before / after) : before / after) : 0.0f;
    for (int i = 0; i < 8; ++i) bent[(size_t) (kPoints + i)] = bent[(size_t) i];
    for (int i = 0; i < n; ++i)
    {
        const float x = (float) i / (float) juce::jmax (1, n - 1) * (float) kPoints;
        const int k = juce::jmin (kPoints, (int) x);
        const float u = x - (float) k;
        out[i] = juce::jlimit (-1.0f, 1.0f, gain * (bent[(size_t) k] + u * (bent[(size_t) k + 1] - bent[(size_t) k])));
    }
}
