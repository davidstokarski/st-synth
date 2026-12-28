#include "FxParts.h"

/*  Drive: seven ways of running out of room, oversampled, as loud with much of it as with little. */

namespace stsynth::fx
{
namespace
{
using Kind = sd::analog::Colour::Kind;
constexpr int kNumDrives = 7;
constexpr float kFoldLean = 0.18f;                              // off the middle, so that a folded sound has even partials, too

bool isColour (DriveType t) noexcept { return t != DriveType::fold && t != DriveType::crush; }

/** Gain in front of the curve. A folder turns over twice as often with every 6 dB: it gets there earlier. */
float gainDb (DriveType t, float amount) noexcept
{
    return t == DriveType::crush ? 0.0f : amount * (t == DriveType::fold ? 27.0f : 36.0f);
}

/** An old converter: a slow clock and few steps, finer towards silence, so that a fading note crumbles late. */
struct CrushSetting
{
    float clockHz, steps;
    explicit CrushSetting (float amount) noexcept
        : clockHz (40000.0f * std::exp2 (-4.4f * amount)), steps (std::exp2 (11.0f - 8.6f * std::sqrt (amount))) {}
};
float quantise (float x, float steps) noexcept
{
    const float v = std::sqrt (std::abs (x)) * steps, q = std::floor (v + 0.5f) / steps;
    return x < 0.0f ? -q * q : q * q;
}

/** sin (x) for sample loops, any x below 1e5 or so. */
inline float sine (float x) noexcept
{
    constexpr float shift = 12582912.0f;
    const float n = (x * 0.31830988618f + shift) - shift;                   // half turns
    const float r = (x - n * 3.140625f) - n * 9.67653589793e-4f, z = r * r;
    const float y = r + r * z * (-1.66666571e-1f + z * (8.33301766e-3f + z * (-1.98066411e-4f + z * 2.60011076e-6f)));
    const float half = n * 0.5f, odd = half - ((half + shift) - shift);     // 0 or +-0.5
    return odd * odd > 0.1f ? -y : y;
}

float curve (DriveType t, float amount, float x) noexcept
{
    const float g = sd::dbToGain (gainDb (t, amount));
    if (t == DriveType::fold)  return std::sin (g * x + kFoldLean) - std::sin (kFoldLean);
    if (t == DriveType::crush) return quantise (x, CrushSetting (amount).steps);
    return sd::analog::Colour::shape ((Kind) t, g * x);
}

/** What keeps the loudness: how loud each curve is behind something whose samples are spread like a bell, by the level that is pushed into
    it, and a trim for what the moving parts and the new partials do to the ear, measured with chords, single notes and a bass. */
struct Levels
{
    static constexpr int places = 32;
    static constexpr float lowest = -30.0f, step = 2.0f;        // dB rms
    float db[kNumDrives][places];
    Levels() noexcept
    {
        for (int t = 0; t < kNumDrives; ++t)
            for (int p = 0; p < places; ++p)
            {
                const float in = lowest + step * (float) p;
                db[t][p] = in;
                if (t == (int) DriveType::crush) continue;
                double weight = 0.0, mean = 0.0, power = 0.0;
                for (int i = -100; i <= 100; ++i)
                {
                    const double x = i * 0.04, w = std::exp (-0.5 * x * x), y = curve ((DriveType) t, 0.0f, (float) x * sd::dbToGain (in));
                    weight += w; mean += w * y; power += w * y * y;
                }
                db[t][p] = (float) (10.0 * std::log10 (std::max (1.0e-12, power / weight - mean * mean / (weight * weight))));
            }
    }
    static const Levels& get() noexcept { static const Levels l; return l; }
    /** Gain in dB for a sound of `level` dB rms. */
    float at (DriveType t, float amount, float level) const noexcept
    {
        const float pushed = level + gainDb (t, amount), p = juce::jlimit (0.0f, (float) (places - 1), (pushed - lowest) / step);
        const int i = std::min ((int) p, places - 2);
        const float* d = db[(int) t];
        static constexpr float trim[kNumDrives] = { -1.2f, 0.0f, -1.5f, -1.2f, -1.2f, -3.0f, -0.5f };      // with everything
        return level - (d[i] + (p - (float) i) * (d[i + 1] - d[i])) + trim[(int) t] * amount * amount;
    }
};

/** How loud the sound is in front of the curves, for Levels: a single note and a chord come out as loud as they went in. It rises at once,
    falls slowly and holds in silence, and goes only two thirds of the way from the middle to what it finds, so that a note that fades
    is still held up by the drive. */
struct InputLevel
{
    float sum = 0.0f, fast = 0.0f, held = 0.0f, up = 0.1f, rise = 0.1f, fall = 0.001f;     // powers; shares per cell

    void prepare (double fs) noexcept
    {
        auto share = [fs] (double seconds) { return (float) (1.0 - std::exp (-kCell / (seconds * fs))); };
        up = share (0.012);
        rise = share (0.004);
        fall = share (0.8);
        reset();
    }
    void reset() noexcept { sum = 0.0f; fast = 0.0f; held = 0.0126f; }                      // -19 dB: a note at its usual level
    void hear (const float* l, const float* r, int n) noexcept { for (int i = 0; i < n; ++i) sum += l[i] * l[i] + r[i] * r[i]; }
    /** Start of a cell: dB rms. */
    float next() noexcept
    {
        fast += up * (sum * (0.5f / (float) kCell) - fast);
        sum = 0.0f;
        if (fast > 1.0e-6f) held += (fast > held ? rise : fall) * (fast - held);
        constexpr float middle = -15.0f;
        return middle + 0.67f * (juce::jlimit (-27.0f, -7.0f, 10.0f * std::log10 (held)) - middle);
    }
};

/** One type at work on both channels, at the high rate. */
struct Shaper
{
    DriveType type = DriveType::tube;
    sd::analog::Colour colour[2];
    sd::analog::Restore restore[2];
    float last[2] {}, held[2] {}, fresh[2] {}, clock[2] {};
    Ramp gain, level, steps, speed;
    double rate = 48000.0;

    void prepare (double r) noexcept { rate = r; for (auto& c : colour) c.prepare (r); reset (type); }
    void reset (DriveType t) noexcept
    {
        type = t;
        for (int c = 0; c < 2; ++c)
        {
            if (isColour (t)) colour[c].reset ((Kind) t);
            restore[c] = {};
            last[c] = kFoldLean;
            held[c] = fresh[c] = clock[c] = 0.0f;
        }
    }
    /** `loudness`: of what comes in, dB. */
    void hold (float amount, float loudness, bool jump) noexcept { level.aim (sd::dbToGain (Levels::get().at (type, amount, loudness)), jump); }
    void aim (float amount, bool jump) noexcept
    {
        gain.aim (sd::dbToGain (gainDb (type, amount)), jump);
        if (type != DriveType::crush) return;
        const CrushSetting s (amount);
        steps.aim (s.steps, jump);
        speed.aim ((float) std::min (1.0, s.clockHz / rate), jump);
    }
    /** x: n samples at the high rate, the first of them `at` samples into the cell; `factor` of them to a sample. */
    void run (int c, float* x, int at, int n, int factor) noexcept
    {
        const float per = 1.0f / (float) factor, start = (float) at;
        auto scale = [&] (const Ramp& r)
        {
            const float from = r.from + r.step * (start + per), step = r.step * per;
            for (int i = 0; i < n; ++i) x[i] *= from + step * (float) i;
        };
        if (type == DriveType::crush)
        {
            for (int i = 0; i < n; ++i)
            {
                const float t = start + (float) (i + 1) * per, v = speed.from + speed.step * t;
                clock[c] += v;
                if (clock[c] >= 1.0f)
                {
                    clock[c] -= 1.0f;
                    // the step falls between two samples of the high rate: this one gets its share of both
                    const float share = std::min (1.0f, clock[c] / v), next = quantise (x[i], steps.from + steps.step * t);
                    x[i] = held[c] + share * (next - held[c]);
                    held[c] = next;
                }
                else x[i] = held[c];
            }
            return;
        }
        scale (gain);
        if (type == DriveType::fold)
        {
            // the mean of the sine on the way from one sample to the next, which has an exact and harmless form:
            // sin (middle) * sin (half) / half; nothing folds back that need not
            float u[kCell * kMaxFactor];
            const float rest = std::sin (kFoldLean);
            for (int i = 0; i < n; ++i) u[i] = juce::jlimit (-3.0e4f, 3.0e4f, x[i] + kFoldLean);
            float before = last[c];
            last[c] = u[n - 1];
            float middle[kCell * kMaxFactor], half[kCell * kMaxFactor];
            middle[0] = 0.5f * (u[0] + before);
            half[0] = 0.5f * (u[0] - before);
            for (int i = 1; i < n; ++i) { middle[i] = 0.5f * (u[i] + u[i - 1]); half[i] = 0.5f * (u[i] - u[i - 1]); }
            for (int i = 0; i < n; ++i)
            {
                const float h = half[i], big = h * h > 1.0e-2f ? h : 1.0f, flat = 1.0f - h * h * (1.0f / 6.0f - h * h * (1.0f / 120.0f));
                const float round = h * h > 1.0e-2f ? sine (h) / big : flat;
                x[i] = sine (middle[i]) * round - rest;
            }
            int i = 0;
            for (; i + 4 <= n; i += 4) sd::store4 (x + i, restore[c].run (sd::load4 (x + i)));
            for (; i < n; ++i) x[i] = restore[c].run (x[i]);
        }
        else colour[c].process ((Kind) type, x, n);
        scale (level);
    }
};

class Drive : public Unit
{
public:
    void prepare (double r) override
    {
        fs = r;
        Levels::get();
        const int index = r < 70000.0 ? 2 : 1;                  // 4x, 2x from 88.2 kHz on
        factor = 1 << index;
        over.prepare (r, kCell, 2, index);
        over.setFactorIndex (index);
        latency = over.getLatencySamples();
        dryLine.prepare (2, latency);
        dryLine.setDelay (latency);
        for (auto& s : shapers) s.prepare (r * factor);
        loudness.prepare (r);
        reset();
    }
    void reset() noexcept override
    {
        over.reset();
        dryLine.reset();
        for (auto& s : shapers) s.reset (s.type);
        for (auto& s : after) s.reset();
        loudness.reset();
        share.aim (1.0f, true);
    }
    void aim (const Scene& s, bool jump) noexcept override
    {
        const float amount = juce::jlimit (0.0f, 1.0f, s.unit (target::driveAmount)), tone = juce::jlimit (-1.0f, 1.0f, s.unit (target::driveTone));
        const bool settled = share.to >= 1.0f;
        const float loud = loudness.next();
        if (shapers[current].type != s.driveType && (settled || jump))
        {
            if (! jump) current = 1 - current;
            shapers[current].reset (s.driveType);
            shapers[current].aim (amount, true);
            shapers[current].hold (amount, loud, true);
            share.aim (jump ? 1.0f : 0.0f, true);
        }
        const float step = (float) (kCell / (0.016 * fs));
        share.aim (std::min (1.0f, share.to + step), jump);
        const bool moves = ! juce::exactlyEqual (amount, lastAmount);
        if (jump || moves || moved || share.from < 1.0f) for (auto& x : shapers) x.aim (amount, jump);
        for (auto& x : shapers) x.hold (amount, loud, jump);
        moved = moves;                                          // (one cell more, so that the ramps come to rest)
        lastAmount = amount;
        if (jump || ! juce::exactlyEqual (tone, lastTone))
        {
            after[0].aim (Section::Set::both (lowCut (fs)), true);
            after[1].aim (Section::Set::both (tilt (tone, fs)), jump);
        }
        else after[1].hold();
        lastTone = tone;
        mix.aim (juce::jlimit (0.0f, 1.0f, s.unit (target::driveMix)), jump);
    }
    void run (float* l, float* r, int at, int n) noexcept override
    {
        float* const x[2] = { l, r };
        const float* const in[2] = { l, r };
        loudness.hear (l, r, n);
        auto high = over.processUp (juce::dsp::AudioBlock<const float> (in, 2, (size_t) n));
        const int m = n * factor;
        const bool changing = ! share.still() || share.to < 1.0f;
        for (int c = 0; c < 2; ++c)
        {
            float* h = high.getChannelPointer ((size_t) c);
            if (changing)
            {
                float other[kCell * kMaxFactor];
                std::copy (h, h + m, other);
                shapers[1 - current].run (c, other, at, m, factor);
                shapers[current].run (c, h, at, m, factor);
                const float per = 1.0f / (float) factor;
                for (int i = 0; i < m; ++i) h[i] = other[i] + (share.from + share.step * ((float) at + (float) (i + 1) * per)) * (h[i] - other[i]);
            }
            else shapers[current].run (c, h, at, m, factor);
        }
        float wet[2][kCell];
        float* const w[2] = { wet[0], wet[1] };
        juce::dsp::AudioBlock<float> out (w, 2, (size_t) n);
        over.processDown (out);

        Double2 pairs[kCell];
        toPairs (wet[0], wet[1], pairs, n);
        Section::run (after, pairs, n);
        fromPairs (pairs, wet[0], wet[1], n);

        for (int c = 0; c < 2; ++c)
        {
            dryLine.processChannel (c, x[c], n);
            for (int i = 0; i < n; ++i) x[c][i] += mix.at (at + i) * (wet[c][i] - x[c][i]);
        }
        dryLine.advance (n);
    }
    int memory() const noexcept override { return 2 * latency + (int) (0.02 * fs); }

private:
    /** Lopsided curves leave a direct current behind. */
    static sd::BiquadCoeffs lowCut (double fs) noexcept
    {
        const double g = std::tan (sd::kPi * 6.0 / fs), a = 1.0 / (1.0 + g);
        return { a, -a, 0.0, (g - 1.0) * a, 0.0 };
    }
    /** Up to 9 dB up on one side of 900 Hz and down on the other. */
    static sd::BiquadCoeffs tilt (float tone, double fs) noexcept
    {
        const double top = std::pow (10.0, tone * 9.0 / 20.0), bottom = 1.0 / top;
        const double g = std::tan (sd::kPi * 900.0 * top / fs), part = g / (1.0 + g);
        return { top + (bottom - top) * part, -top * (1.0 - 2.0 * part) + (bottom - top) * part, 0.0, 2.0 * part - 1.0, 0.0 };
    }

    double fs = 48000.0;
    int factor = 4, latency = 0, current = 0;
    sd::Oversampler over;
    sd::DelayLine dryLine;
    Shaper shapers[2];
    InputLevel loudness;
    Ramp share, mix;                                            // share: of the current shaper; the other one is on its way out
    std::array<Section, 2> after;
    float lastAmount = -1.0f, lastTone = 0.0f;
    bool moved = false;
};
}

std::unique_ptr<Unit> makeDrive() { return std::make_unique<Drive>(); }
}

float stsynth::Effects::driveCurve (DriveType type, float amount, float x) noexcept
{
    using namespace fx;
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (type == DriveType::crush)
    {
        const float steps = std::round (std::exp2 (5.0f - 3.4f * amount));   // fewer than there are: a thousand steps are a straight line to the eye
        return std::floor (x * steps + 0.5f) / steps;
    }
    const float most = type == DriveType::fold ? 1.0f + std::sin (kFoldLean) : std::max (std::abs (curve (type, amount, 1.0f)), std::abs (curve (type, amount, -1.0f)));
    return juce::jlimit (-1.0f, 1.0f, curve (type, amount, x) / most);
}
