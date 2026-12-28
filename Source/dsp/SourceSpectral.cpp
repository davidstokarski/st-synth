#include "SourceParts.h"

/*  Spectra. Partials are written into a transform as the few bins a windowed sine has there, four hops of 512 to a window of 2048, at a
    rate of 80 to 160 kHz whatever the oversampling: that is one or two inverse transforms per 5 ms for any number of partials and
    copies, at any frequency, harmonic or not. The window is then exchanged for one that adds up to 1 with its neighbours, so a steady
    partial is steady to about -90 dB.

    The result goes into a ring, and the ring is read at the speed the pitch asks for: glides, bends and FM move every partial
    exactly, sample by sample. Only a glide by more than a third moves the ring to another fundamental, faded over one hop.

    With drift every partial swells and leans to one side by itself, slowly, the low ones less: a held note never stands still. */

namespace stsynth::source
{
namespace
{
    constexpr int kPartials = Spectrum::kPartials;

    struct Tables
    {
        static constexpr int kSteps = 64;
        std::array<std::array<float, 8>, kSteps + 1> lobe;      // the window's spectrum at bins -3 .. 4 around a partial, per 1/64 of a bin
        std::array<float, 1024> window;                         // from 512 before the middle of a frame to 512 after it
        std::array<float, kPartials> logNumber;                 // ln (k + 1)
        Tables()
        {
            constexpr double a[4] = { 0.35875, 0.48829, 0.14128, 0.01168 }, pi = juce::MathConstants<double>::pi;
            auto sinc = [] (double x) { return std::abs (x) < 1.0e-9 ? 1.0 : std::sin (pi * x) / (pi * x); };
            for (int s = 0; s <= kSteps; ++s)
                for (int b = 0; b < 8; ++b)
                {
                    const double x = (double) (b - 3) - (double) s / kSteps;
                    double y = a[0] * sinc (x);
                    for (int m = 1; m < 4; ++m) y += 0.5 * a[m] * (sinc (x - m) + sinc (x + m));
                    lobe[(size_t) s][(size_t) b] = (float) y;
                }
            for (int i = 0; i < 1024; ++i)
            {
                const double x = (double) (i - 512), t = 2.0 * pi * x / 2048.0;
                const double seen = a[0] + a[1] * std::cos (t) + a[2] * std::cos (2.0 * t) + a[3] * std::cos (3.0 * t);
                window[(size_t) i] = (float) ((0.5 + 0.5 * std::cos (pi * x / 512.0)) / seen);
            }
            for (int k = 0; k < kPartials; ++k) logNumber[(size_t) k] = (float) std::log (k + 1.0);
        }
    };
    const Tables& tables() { static const Tables t; return t; }
}

void shapePartials (const Spectrum& s, float position, const Warp (&warp)[2], const float (&amount)[2], Partials& p) noexcept
{
    const float f = juce::jlimit (0.0f, 1.0f, position) * (float) (s.numFrames - 1);
    const int a = juce::jlimit (0, juce::jmax (0, s.numFrames - 2), (int) f), b = juce::jmin (s.numFrames - 1, a + 1);
    const float u = f - (float) a;
    const float* const m0 = s.frame (a); const float* const m1 = s.frame (b);
    const float* const n0 = s.breath (a); const float* const n1 = s.breath (b);
    for (size_t k = 0; k < (size_t) kPartials; ++k)
    {
        p.ratio[k] = (float) (k + 1);
        p.level[k] = m0[k] + u * (m1[k] - m0[k]);
        p.breath[k] = juce::jlimit (0.0f, 1.0f, n0[k] + u * (n1[k] - n0[k]));
    }
    p.blur = 0.0f;
    for (int slot = 0; slot < 2; ++slot)
    {
        const float x = juce::jlimit (0.0f, 1.0f, amount[slot]);
        if (x <= 0.0f) continue;
        if (warp[slot] == Warp::smear)                  // every partial shares with its neighbours, up to a dozen on each side
        {
            const float c = 0.92f * std::sqrt (x) * x, d = 1.0f - c;
            float y = p.level[0], z = p.breath[0];
            auto share = [&] (size_t k) { p.level[k] = y = d * p.level[k] + c * y; p.breath[k] = z = d * p.breath[k] + c * z; };
            for (size_t k = 0; k < (size_t) kPartials; ++k) share (k);
            for (size_t k = (size_t) kPartials; k-- > 0;) share (k);
            p.blur = 1.0f - (1.0f - p.blur) * (1.0f - x);
        }
        else if (warp[slot] == Warp::stretch)           // from harmonic over strings and bars to a gong: partial k at k^1 .. k^1.5
        {
            const auto& ln = tables().logNumber;
            const float power = 0.5f * x * x;
            for (size_t k = 0; k < (size_t) kPartials; ++k) p.ratio[k] *= quickExp (power * ln[k]);
        }
        else if (warp[slot] == Warp::shift)             // all partials up by the same distance, 0 .. 8 fundamentals
        {
            for (auto& r : p.ratio) r += 8.0f * x * x;
        }
        else if (warp[slot] == Warp::comb)              // valleys closer and closer, until every second partial is gone
        {
            const float period = 16.0f * quickExp (x * -2.0794415f), depth = juce::jmin (1.0f, 5.0f * x) * 0.5f, turn = kTwoPi1 / period;
            for (size_t k = 0; k < (size_t) kPartials; ++k) p.level[k] *= 1.0f - depth + depth * std::cos (turn * (float) k);
        }
    }
    float power = 1.0e-20f;
    for (float v : p.level) power += v * v;
    const float gain = 1.0f / std::sqrt (power);
    for (auto& v : p.level) v = std::isfinite (v) ? v * gain : 0.0f;
}

//==============================================================================
void SpectralVoice::prepare (double rate, Workbench& b)
{
    tables();
    bench = &b;
    ringRate = rate < 80000.0 ? 2.0 * rate : rate;
    while (ringRate < 80000.0) ringRate *= 2.0;
    while (ringRate >= 160000.0) ringRate *= 0.5;
    for (int ch = 0; ch < 2; ++ch) { ring[ch].assign ((size_t) kRing + 8, 0.0f); tail[ch].assign ((size_t) kHop, 0.0f); }
    phase.assign ((size_t) (kMaxUnison * kPartials), 0.0f);
}

void SpectralVoice::start (const Chunk& c, const Spectrum&, const Unison&, Random& random) noexcept
{
    reach = c.has (Warp::fmA, Warp::fmSub) ? 1024 : 0;
    first = true;
    faded = 0;
    written = -reach;
    place = 2 << 20;                                                // curve4 looks one sample back
    base = c.hzTo;
    step = ringRate / c.rate;
    bases.fill (base);
    phaseKnob = c.phase.to;
    scatter = c.fixed->randomPhase;
    for (auto& x : phase) x = scatter * random.unit() - 0.25f;      // sines when nothing is random; addFrame adds the start phase
    late = c.drift > 0.0f ? kStartsApart * c.drift * random.swing() : 0.0f;
    for (int side = 0; side < 2; ++side) { wander[side].fill (0.0f); breathRe[side].fill (0.0f); breathIm[side].fill (0.0f); }
    wandering = false;
    swell.fill (0.0f);
    lean.fill (0.0f);
    swellTo.fill (0.0f);
    leanTo.fill (0.0f);
    roams = false;
    turn = 0;
    slope = lastShift = 0.0f;
    for (int ch = 0; ch < 2; ++ch) std::fill (tail[ch].begin(), tail[ch].end(), 0.0f);
}

double SpectralVoice::baseAt (std::int64_t sample) const noexcept
{
    const auto frame = sample >> 9;                                 // kHop = 512
    const double t = (double) (sample - (frame << 9)) / kHop, a = bases[(size_t) (frame & 7)], b = bases[(size_t) ((frame + 1) & 7)];
    return a + (b - a) * t;
}

/** An eighth of the partials at a time goes on by a small step; each finds a new goal about every 0.7 s. */
void SpectralVoice::roam (float drift, float hz, Random& random) noexcept
{
    constexpr int kTurns = 8;
    if (drift <= 0.0f && ! roams) return;
    const float amount = drift * (2.0f - drift), loud = 0.35f * amount, aside = 0.8f * amount;
    const bool begins = ! roams;
    for (int k = begins ? 0 : turn; k < kPartials; k += begins ? 1 : kTurns)
    {
        const auto i = (size_t) k;
        if (begins || random.unit() < 0.06f) { swellTo[i] = random.swing(); leanTo[i] = random.swing(); }
        const float by = begins ? 0.5f : 0.1f, high = partials.ratio[i] * hz * (1.0f / 700.0f);
        swell[i] += by * (loud * swellTo[i] - swell[i]);
        lean[i] += by * (aside * juce::jmin (1.0f, high * high) * leanTo[i] - lean[i]);
    }
    turn = (turn + 1) % kTurns;
    roams = true;
    for (size_t k = 0; k < (size_t) kPartials; ++k) partials.level[k] *= 1.0f + swell[k];
}

void SpectralVoice::addFrame (const Chunk& c, float t, const Spectrum& s, const Unison& unison, Random& random) noexcept
{
    const double hz = c.hzFrom + (c.hzTo - c.hzFrom) * (double) t;
    if (hz > base * 1.3 || hz * 1.3 < base) base = hz;
    if (! first) written += kHop;
    bases[(size_t) ((written >> 9) & 7)] = base;

    const float amount[2] { c.amount[0].at (t), c.amount[1].at (t) }, detune = c.detune.at (t);
    shapePartials (s, c.position.at (t), c.warp, amount, partials);
    roam (c.drift, (float) hz, random);

    // what may sound: nothing the output could not hold, and nothing that is much too soft to be heard
    std::array<float, kMaxUnison> gl, gr;
    unison.weigh (c.blend.at (t), gl.data(), gr.data());
    if (first) inStep.beginEqual (scatter, gl.data(), unison.count);
    const float together = inStep.after (first ? 0.0 : base / ringRate * kHop, unison.spread (detune, gl.data()));
    // FM lets the partials swing far above their place: what would fold back into the audible is left out
    const double swing = 1.0 + 0.8 * (double) slope * c.rate / hz;
    const float highest = (float) (juce::jmax (hz, base) * unison.highest (detune) / juce::jmin (22000.0, 0.46 * c.rate, juce::jmax (0.5 * c.rate, c.rate - 22000.0) / swing));
    const float perSample = (float) (base / ringRate);
    float kept = 1.0e-20f;
    for (size_t k = 0; k < (size_t) kPartials; ++k) partials.level[k] *= juce::jlimit (0.0f, 1.0f, (1.0f - partials.ratio[k] * highest) * 12.0f) * topOf (partials.ratio[k] * (float) hz);
    for (float v : partials.level) kept += v * v;
    int count = 0;
    std::array<int, kPartials> number;                              // of the partials that are left
    for (int k = 0; k < kPartials; ++k) if (partials.level[(size_t) k] > 1.0e-5f) number[(size_t) count++] = k;
    const float gain = 1.4142136f * kSteady / juce::jmax (std::sqrt (kept), 0.35f);

    // phases: half a hop at the old frequency, half at the new, so that two frames agree in the middle between them
    std::array<float, kPartials> pace1;
    const float knob = c.phase.at (t), turned = first ? knob + late + (float) written * perSample : knob - phaseKnob;
    phaseKnob = knob;
    for (size_t k = 0; k < (size_t) kPartials; ++k) pace1[k] = 0.5f * (float) kHop * perSample * partials.ratio[k];
    std::array<float, kMaxUnison> paceOf1 {};
    for (int u = 0; u < unison.count; ++u) paceOf1[(size_t) u] = (float) unison.ratio (u, detune);
    for (int u = 0; u < unison.count; ++u)
    {
        float* x = phase.data() + u * kPartials;
        const float before = first ? 0.0f : paceOf[(size_t) u], now = first ? 0.0f : paceOf1[(size_t) u];
        for (size_t k = 0; k < (size_t) kPartials; ++k)
        {
            const float y = x[k] + before * pace[k] + now * pace1[k] + turned * partials.ratio[k];
            x[k] = y - std::floor (y);
        }
    }
    pace = pace1;
    paceOf = paceOf1;
    if (partials.blur > 0.0f)
    {
        wandering = true;
        const float most = 0.13f * partials.blur * 0.8660254f;
        for (int side = 0; side < 2; ++side)
            for (size_t k = 0; k < (size_t) kPartials; ++k)
                wander[side][k] += most * juce::jmin (1.0f, 0.25f + partials.ratio[k] * (float) base * 0.0025f) * (random.swing() + random.swing());
    }

    // the partials as bins
    const int binsUsed = juce::jmin (kSize / 2, (int) (0.26 * kSize) + 40);
    auto& bins = bench->bins;
    auto& fft = bench->small;
    std::fill (bins.begin(), bins.begin() + (kPad + binsUsed + kPad) * 4, 0.0f);
    auto* const out = bins.data() + kPad * 4;
    const auto& lobes = tables().lobe;
    auto add = [out, &lobes] (float bin, Float4 side) noexcept
    {
        const int whole = (int) bin;
        const float x = (bin - (float) whole) * (float) Tables::kSteps;
        const auto row = (size_t) x;
        const Float4 u = four (x - (float) row);
        const float* a = lobes[row].data(); const float* b = lobes[row + 1].data();
        const Float4 w[2] { load4 (a) + u * (load4 (b) - load4 (a)), load4 (a + 4) + u * (load4 (b + 4) - load4 (a + 4)) };
        float* y = out + (whole - 3) * 4;
        for (int j = 0; j < 8; ++j) store4 (y + 4 * j, load4 (y + 4 * j) + side * four (lane (w[j / 4], j % 4)));
    };
    const float perBin = perSample * (float) kSize;
    std::array<float, kPartials> angle, sine[2], cosine[2], level;
    bool breathes = false;
    for (int i = 0; i < count; ++i)
    {
        const auto k = (size_t) number[(size_t) i];
        level[(size_t) i] = 0.5f * gain * partials.level[k] * lift (partials.ratio[k] * perSample);
        breathes = breathes || partials.breath[k] > 0.001f;
    }
    for (int u = 0; u < unison.count; ++u)
    {
        const float* x = phase.data() + u * kPartials;
        for (int side = 0; side < (wandering ? 2 : 1); ++side)
        {
            for (int i = 0; i < count; ++i) { const auto k = (size_t) number[(size_t) i]; angle[(size_t) i] = x[k] + wander[side][k]; }
            sinesOf (angle.data(), sine[side].data(), cosine[side].data(), count);
        }
        const auto& sine1 = sine[wandering ? 1 : 0];
        const auto& cosine1 = cosine[wandering ? 1 : 0];
        const float l = gl[(size_t) u] * together, r = gr[(size_t) u] * together;
        for (int i = 0; i < count; ++i)
        {
            const auto j = (size_t) i, k = (size_t) number[j];
            const float g = level[j] * std::sqrt (1.0f - partials.breath[k]), toLeft = g * l * (1.0f - lean[k]), toRight = g * r * (1.0f + lean[k]);
            const float side[4] = { toLeft * cosine[0][j], toLeft * sine[0][j], toRight * cosine1[j], toRight * sine1[j] };
            add (partials.ratio[k] * paceOf[(size_t) u] * perBin, load4 (side));
        }
    }
    if (breathes)                                                   // breath: the same place, but size and phase wander from frame to frame
    {
        const float keep = first ? 0.0f : 0.55f, fresh = 0.8660254f * std::sqrt (1.0f - keep * keep);
        for (int i = 0; i < count; ++i)
        {
            const auto j = (size_t) i, k = (size_t) number[j];
            for (int side = 0; side < 2; ++side)
            {
                breathRe[side][k] = keep * breathRe[side][k] + fresh * (random.swing() + random.swing());
                breathIm[side][k] = keep * breathIm[side][k] + fresh * (random.swing() + random.swing());
            }
            const float g = level[j] * std::sqrt (partials.breath[k]);
            const float side[4] = { g * breathRe[0][k], g * breathIm[0][k], g * breathRe[1][k], g * breathIm[1][k] };
            add (partials.ratio[k] * perBin, load4 (side));
        }
    }

    // what fell below 0 Hz is the mirror image of a real sound
    for (int b = 1; b <= 3; ++b)
        for (int k = 0; k < 4; ++k) out[4 * b + k] += (k & 1) != 0 ? -out[-4 * b + k] : out[-4 * b + k];
    for (int k = 0; k < 4; ++k) out[k] = (k & 1) != 0 ? 0.0f : 2.0f * out[k];

    const auto& window = tables().window;
    const bool twoSides = unison.count > 1 || wandering || breathes || roams;
    const float scale = fft.inverseScale() * (float) kSize;
    const auto at = (size_t) ((written - kHop) & (kRing - 1));
    alignas (kTransformAlign) float re[kSize / 2], im[kSize / 2], time[kSize];
    for (int ch = 0; ch < 2; ++ch)
    {
        if (ch == 0 || twoSides)
        {
            for (int b = 0; b < binsUsed; ++b) { re[b] = scale * out[4 * b + 2 * ch]; im[b] = scale * out[4 * b + 2 * ch + 1]; }
            std::fill (re + binsUsed, re + kSize / 2, 0.0f);
            std::fill (im + binsUsed, im + kSize / 2, 0.0f);
            fft.inverseUnscaled (re, im, time);
        }
        float* d = ring[ch].data() + at;
        if (! first) for (int i = 0; i < kHop; ++i) d[i] = tail[ch][(size_t) i] + window[(size_t) i] * time[kSize - kHop + i];
        if (at == 0) std::copy (d, d + 8, ring[ch].data() + kRing);
        for (int i = 0; i < kHop; ++i) tail[ch][(size_t) i] = window[(size_t) (kHop + i)] * time[i];
    }
    first = false;
}

void SpectralVoice::render (const Chunk& c, const Spectrum& s, const Unison& unison, Random& random, float* l, float* r) noexcept
{
    const int n = c.n;
    const double to = c.hzTo / baseAt (place >> 20) * ringRate / c.rate;
    const double advance = 0.5 * (step + to) * n, from = (double) place / 1048576.0;
    while (first || (double) written < from + advance + 4.0 + reach)
        addFrame (c, juce::jlimit (0.0f, 1.0f, (float) (((double) written - 4.0 - reach - from) / juce::jmax (1.0e-6, advance))), s, unison, random);

    const auto step0 = (std::uint32_t) std::lrint (step * 1048576.0);
    const auto bend = (std::uint32_t) (std::int32_t) std::lrint ((to - step) / n * 1048576.0);
    step = to;
    const auto place0 = (std::uint32_t) (std::uint64_t) place - (1u << 20);
    std::uint32_t at[kRoom];
    std::uint32_t p = place0, by = step0;
    for (int i = 0; i < n + 3; ++i) { at[i] = p; p += by; by += bend; }
    if (c.shift != nullptr && reach > 0)
    {
        const float perCycle = (float) (ringRate / baseAt (place >> 20)), most = (float) reach - 4.0f;
        for (int i = 0; i < n; ++i) { slope += 0.002f * (std::abs (c.shift[i] - lastShift) - slope); lastShift = c.shift[i]; }
        for (int i = 0; i < n; ++i) at[i] += (std::uint32_t) (std::int32_t) (juce::jlimit (-most, most, c.shift[i] * perCycle) * 1048576.0f);
    }
    const auto count = (std::int64_t) n;
    place += count * (std::int64_t) step0 + (std::int64_t) (std::int32_t) bend * (count * (count - 1) / 2);

    alignas (16) float y[4];
    for (int i = 0; i < n; i += 4)
    {
        int k[4];
        const Float4 f = split (loadPhases (at + i), 12, k);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* t = ring[ch].data();
            Float4 a = load4 (t + k[0]), b = load4 (t + k[1]), d = load4 (t + k[2]), e = load4 (t + k[3]);
            transpose (a, b, d, e);
            float* x = (ch == 0 ? l : r) + i;
            const Float4 z = curve4 (a, b, d, e, f);
            if (i + 4 <= n) store4 (x, z);
            else { store4 (y, z); for (int j = 0; i + j < n; ++j) x[j] = y[j]; }
        }
    }
    const int fadeLength = juce::jmax (4, (int) (0.0005 * c.rate));
    for (int i = 0; i < n && faded < fadeLength; ++i)
    {
        const float t = (float) ++faded / (float) fadeLength, g = t * t * (3.0f - 2.0f * t);
        l[i] *= g;
        r[i] *= g;
    }
}

} // namespace stsynth::source

//==============================================================================
int stsynth::drawPartials (const Spectrum& s, float position, Warp warp1, float amount1, Warp warp2, float amount2, float* ratio, float* level, int max)
{
    if (s.numFrames <= 0) return 0;
    source::Partials p;
    const Warp warp[2] { warp1, warp2 };
    const float amount[2] { amount1, amount2 };
    source::shapePartials (s, position, warp, amount, p);
    const float most = *std::max_element (p.level.begin(), p.level.end());
    int n = 0;
    for (size_t k = 0; k < (size_t) source::kPartials && n < max; ++k)
        if (p.level[k] > 1.0e-4f * most) { ratio[n] = p.ratio[k]; level[n++] = p.level[k] / juce::jmax (1.0e-9f, most); }
    return n;
}
