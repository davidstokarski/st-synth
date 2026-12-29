#include "Content.h"
#include <mutex>

/*  The sounds that come with the plug-in, all of them calculated: tables from harmonics and bent sines, spectra from formulas,
    recordings from ringing modes, played cycles and shaped noise. Every number that looks random comes from a fixed seed. */

namespace stsynth
{
namespace
{
constexpr double kPi = juce::MathConstants<double>::pi, kTau = juce::MathConstants<double>::twoPi;

double mix (double a, double b, double t) noexcept      { return a + (b - a) * t; }
double ease (double t) noexcept                         { t = juce::jlimit (0.0, 1.0, t); return t * t * (3.0 - 2.0 * t); }
/** A hill of height 1 around `centre`. */
double hill (double x, double centre, double width) noexcept { const double d = (x - centre) / width; return std::exp (-d * d); }

struct Rng
{
    std::uint32_t s;
    explicit Rng (std::uint32_t seed) noexcept : s (seed * 2654435761u + 1013904223u) { if (s == 0) s = 1; next(); next(); }
    std::uint32_t next() noexcept   { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() noexcept            { return (float) (next() >> 8) * (1.0f / 16777216.0f); }             // 0..1
    float bi() noexcept             { return (float) (std::int32_t) next() * (1.0f / 2147483648.0f); }   // -1..1
    double in (double lo, double hi) noexcept { return mix (lo, hi, uni()); }
};
/** The same number 0..1 for the same pair, whatever was asked before. */
float chance (int seed, int k) noexcept { return Rng ((std::uint32_t) (seed * 7919 + k * 104729 + 17)).uni(); }
/** A slow wandering -1..1 of its own for each k, that comes back to where it began after t = 1. */
double wander (int seed, int k, double t) noexcept
{
    double v = 0.0;
    for (int n = 1; n <= 3; ++n) v += std::sin (kTau * (n * t + chance (seed, 4 * k + n))) * (0.54 - 0.11 * n);
    return v;
}

//==============================================================================
// Tables
//==============================================================================
using Cycle = std::vector<float>;
using Frames = std::vector<Cycle>;
constexpr int kHarmonics = Wavetable::kSize / 2;

/** Harmonics 1 .. 1023 of a cycle. */
struct Harmonics
{
    std::array<float, (size_t) kHarmonics> sine {}, cosine {};
    void add (int k, double level, double phase = 0.0) noexcept
    {
        if (k < 1 || k >= kHarmonics) return;
        sine[(size_t) k] += (float) (level * std::cos (phase));
        cosine[(size_t) k] += (float) (level * std::sin (phase));
    }
};

/** Turns harmonics and formulas into cycles. Formulas are calculated at four times the size of a cycle: what a hard bend makes above
    the last harmonic is cut off instead of folding back. */
class Bench
{
public:
    static constexpr int kFine = 4 * Wavetable::kSize;

    Cycle from (const Harmonics& h) { return render (h, small, Wavetable::kSize); }
    /** value (place in the cycle, 0..1). `top`: see soften(). */
    template <typename F> Cycle draw (F&& value, double top = 1.0e9)
    {
        for (int i = 0; i < kFine; ++i) fine[(size_t) i] = (float) value ((double) i / kFine);
        return from (soften (analyse(), top));
    }
    /** The harmonics, brought to a peak of 1, through a curve. `top`: see soften(). */
    template <typename F> Cycle bend (const Harmonics& h, F&& curve, double top = 1.0e9)
    {
        fine = render (h, big, kFine);
        float peak = 1.0e-9f;
        for (float v : fine) peak = juce::jmax (peak, std::abs (v));
        for (auto& v : fine) v = (float) curve ((double) (v / peak));
        return from (soften (analyse(), top));
    }
    /** Takes the edge off: harmonic `top` is half as strong, what is above it falls 12 dB an octave faster. Whatever is bent or cut has a top
        that never changes, and that is heard as hiss, not as part of the tone. */
    static Harmonics soften (Harmonics h, double top)
    {
        for (int k = 1; k < kHarmonics; ++k)
        {
            const float g = (float) (1.0 / (1.0 + juce::square (k / top)));
            h.sine[(size_t) k] *= g;
            h.cosine[(size_t) k] *= g;
        }
        return h;
    }
    template <typename F> Harmonics harmonicsOf (F&& value)
    {
        for (int i = 0; i < kFine; ++i) fine[(size_t) i] = (float) value ((double) i / kFine);
        return analyse();
    }

private:
    st::dsp::RealFft small { 11 }, big { 13 };
    std::vector<float> fine = std::vector<float> ((size_t) kFine), re = std::vector<float> ((size_t) kFine / 2), im = std::vector<float> ((size_t) kFine / 2);

    Harmonics analyse()
    {
        Harmonics h;
        big.forward (fine.data(), re.data(), im.data());
        for (size_t k = 1; k < (size_t) kHarmonics; ++k) { h.cosine[k] = re[k] * (2.0f / (float) kFine); h.sine[k] = -im[k] * (2.0f / (float) kFine); }
        return h;
    }
    Cycle render (const Harmonics& h, st::dsp::RealFft& fft, int size)
    {
        std::fill (re.begin(), re.end(), 0.0f);
        std::fill (im.begin(), im.end(), 0.0f);
        for (size_t k = 1; k < (size_t) kHarmonics; ++k)
        {
            // the last harmonics fade, so that a jump in the cycle does not ring to its end
            const float top = k <= 640 ? 1.0f : 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (k - 640) / 384.0f);
            re[k] = 0.5f * (float) size * top * h.cosine[k];
            im[k] = -0.5f * (float) size * top * h.sine[k];
        }
        Cycle c ((size_t) size);
        fft.inverse (re.data(), im.data(), c.data());
        return c;
    }
};

template <typename F> Frames frames (int count, F&& one)
{
    Frames f;
    f.reserve ((size_t) count);
    for (int i = 0; i < count; ++i) f.push_back (one ((double) i / (count - 1)));
    return f;
}
/** From stop to stop, resting a little at each. */
template <size_t N> double along (const std::array<double, N>& stops, double t) noexcept
{
    const double at = juce::jlimit (0.0, (double) N - 1.0, t * (double) (N - 1));
    const size_t i = juce::jmin (N - 2, (size_t) at);
    return mix (stops[i], stops[i + 1], ease (at - (double) i));
}

/** How a throat colours a frequency: 0 = "oo", 1 = "oh", 2 = "ah", 3 = "eh", 4 = "ee". */
double throat (double hz, double vowel, double narrow = 1.0) noexcept
{
    static constexpr double f[5][5] = { { 320, 800, 2300, 3300, 4400 }, { 460, 880, 2500, 3350, 4400 }, { 750, 1150, 2550, 3500, 4600 }, { 530, 1800, 2550, 3600, 4700 }, { 300, 2250, 2950, 3700, 4800 } };
    static constexpr double level[5][5] = { { 1, 0.42, 0.06, 0.05, 0.02 }, { 1, 0.6, 0.09, 0.08, 0.03 }, { 1, 0.75, 0.28, 0.2, 0.08 }, { 1, 0.5, 0.36, 0.22, 0.09 }, { 1, 0.3, 0.32, 0.26, 0.1 } };
    static constexpr double width[5] = { 80, 100, 140, 190, 260 };
    vowel = juce::jlimit (0.0, 3.9999, vowel);
    const int i = (int) vowel;
    const double u = ease (vowel - i);
    double sum = 0.0;
    for (int k = 0; k < 5; ++k)
    {
        const double centre = f[i][k] * std::pow (f[i + 1][k] / f[i][k], u);
        const double d = (hz - centre) / (width[k] / narrow);
        sum += mix (level[i][k], level[i + 1][k], u) / std::sqrt (1.0 + d * d);
    }
    return sum;
}

struct TableMaker { const char* name; Frames (*make) (Bench&); };
const TableMaker tableMakers[] =
{
    { "Basic Shapes", [] (Bench& b) { return frames (64, [&] (double t)
    {
        // sine, triangle, saw, square at thirds of the way
        const double at = t * 3.0;
        Harmonics h;
        for (int k = 1; k < kHarmonics; ++k)
        {
            const bool odd = (k & 1) != 0;
            const double sine = k == 1 ? 1.0 : 0.0, saw = 0.6366 / k, square = odd ? 1.2732 / k : 0.0;
            const double triangle = odd ? 0.8106 / ((double) k * k) * (((k - 1) / 2) % 2 == 0 ? 1.0 : -1.0) : 0.0;
            h.add (k, at < 1.0 ? mix (sine, triangle, at) : at < 2.0 ? mix (triangle, saw, at - 1.0) : mix (saw, square, at - 2.0));
        }
        return b.from (h);
    }); } },
    { "Pulse Width", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double width = mix (0.5, 0.045, t);
        Harmonics h;
        for (int k = 1; k < kHarmonics; ++k) h.add (k, std::sin (kPi * k * width) / k, 0.5 * kPi);
        return b.from (Bench::soften (h, 130.0));
    }); } },
    { "Vowel Fold", [] (Bench& b) { return frames (64, [&] (double t)
    {
        Harmonics h;
        for (int k = 1; k <= 180; ++k)
        {
            const double formants = 2.6 * hill (k, 2.5 + 9.0 * t, 2.6) + 1.4 * hill (k, 19.0 - 9.0 * std::sin (kPi * t), 3.6) + 0.8 * hill (k, 26.0 + 10.0 * std::sin (2.0 * kPi * t), 5.5);
            h.add (k, -(k % 2 == 0 ? 1.0 : -1.0) / k * (0.45 + formants) * std::exp (-k / 60.0));
        }
        const double drive = 1.4 + 0.9 * t;
        return b.bend (h, [drive] (double x) { return std::sin (1.9 * std::tanh (drive * x)); }, 24.0 + 14.0 * std::sin (kPi * t));
    }); } },
    { "Velvet Saw", [] (Bench& b) { return frames (48, [&] (double t)
    {
        // the pile leans the other way as the cloth opens
        const double cut = 1.3 * std::pow (150.0, t);
        Harmonics h;
        for (int k = 1; k < kHarmonics; ++k) h.add (k, (1.0 + 0.26 * std::cos (0.71 * k - 5.0 * t)) / k / (1.0 + std::pow (k / cut, 2.0)), 0.22 * std::log ((double) k));
        return b.from (h);
    }); } },
    { "Night Saws", [] (Bench& b) { return frames (64, [&] (double t)
    {
        // three saws sliding against each other, as levels only: the phases stay, so that the frames never cancel
        const double a = 0.03 + 0.47 * t, c = 0.05 + 0.29 * t;
        Harmonics h;
        for (int k = 1; k < 700; ++k)
        {
            const double depth = 0.96 * std::exp (-k / 120.0) * (k == 1 ? 0.5 : 1.0);
            h.add (k, std::sqrt ((1.0 + depth * std::cos (kTau * k * a)) * (1.0 + depth * std::cos (kTau * k * c + 0.6))) / std::pow (k, 1.1), 0.35 * std::log ((double) k));
        }
        return b.bend (h, [] (double x) { return std::tanh (1.25 * x); }, 62.0);
    }); } },
    { "Glass Ratio", [] (Bench& b) { return frames (64, [&] (double t)
    {
        return b.draw ([t] (double p) { const double x = kTau * p; return std::sin (x + (0.2 + 3.3 * t) * std::sin (2.0 * x + 1.2 * t)) + 0.16 * t * std::sin (7.0 * x + 1.4 * t * std::sin (3.0 * x)); });
    }); } },
    { "Iron Bell", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double i1 = 0.08 + 2.3 * t, i2 = 0.1 + 1.7 * t;
        return b.draw ([=] (double p)
        {
            const double x = kTau * p;
            return 0.62 * std::sin (x + i1 * std::sin (7.0 * x)) + (0.12 + 0.3 * t) * std::sin (5.0 * x + i2 * std::sin (11.0 * x) + 0.4);
        });
    }); } },
    { "Paper Fold", [] (Bench& b) { return frames (64, [&] (double t)
    {
        return b.draw ([t] (double p)
        {
            const double x = kTau * p, g = (std::sin (x) + 0.55 * t * std::sin (3.0 * x + 2.0 * t)) * (1.0 + 2.9 * t);
            return std::sin (1.35 * g + 0.35 * t) - std::sin (0.35 * t);
        });
    }); } },
    { "Harmonic Climb", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double centre = 0.3 + 4.9 * t;                    // octaves above the fundamental
        double weight[128] = {}, power = 1.0e-9;
        for (int k = 1; k < 128; ++k) { weight[k] = hill (std::log2 ((double) k), centre, 0.24 + 0.4 * std::exp (-0.8 * centre)); power += weight[k] * weight[k]; }
        Harmonics h;
        for (int k = 1; k < 128; ++k) h.add (k, 0.85 * weight[k] / std::sqrt (power) + 0.55 / (k * k * (1.0 + 0.4 * k)), 0.9 * k);
        return b.from (h);
    }); } },
    { "Wheel Organ", [] (Bench& b) { return frames (40, [&] (double t)
    {
        static constexpr int foot[8] = { 1, 2, 3, 4, 5, 6, 8, 12 };
        static constexpr std::array<double, 6> bars[8] = { { 8, 8, 8, 6, 7, 8 }, { 1, 5, 8, 3, 8, 8 }, { 0, 1, 7, 8, 5, 8 }, { 0, 4, 1, 1, 8, 8 },
                                                           { 0, 0, 0, 5, 3, 8 }, { 0, 0, 1, 1, 6, 8 }, { 0, 2, 0, 5, 8, 8 }, { 0, 0, 0, 1, 3, 6 } };
        Harmonics h;
        for (int i = 0; i < 8; ++i)
        {
            const double bar = along (bars[i], t), level = bar <= 0.0 ? 0.0 : std::pow (10.0, -0.15 * (8.0 - bar)) * juce::jmin (1.0, bar);
            h.add (foot[i], level, 0.7 * i);
            h.add (2 * foot[i], 0.035 * level, 1.1 * i);        // wheels are not quite round
            h.add (3 * foot[i], 0.02 * level, 0.3 * i);
        }
        return b.bend (h, [] (double x) { const double y = 1.35 * x + 0.12; return y / std::sqrt (1.0 + y * y); });
    }); } },
    { "Tower Glass", [] (Bench& b) { return frames (48, [&] (double t)
    {
        static constexpr int partial[11] = { 1, 3, 4, 7, 11, 13, 18, 23, 29, 37, 46 };
        Harmonics h;
        for (int i = 0; i < 11; ++i)
            h.add (partial[i], std::pow (0.83, i) * std::exp (-t * (0.077 * i * i + 0.35 * i)) * (0.66 + 0.34 * std::cos (kTau * (t * (1 + i % 3) + chance (31, i)))), kTau * chance (32, i));
        return b.from (h);
    }); } },
    { "Bit Ladder", [] (Bench& b)
    {
        // a sine and its octave on fewer and fewer steps, in time and in height
        static constexpr int steps[8] = { 256, 64, 32, 24, 16, 12, 8, 6 }, heights[8] = { 64, 16, 12, 8, 6, 4, 3, 2 };
        std::vector<Harmonics> stop;
        for (int i = 0; i < 8; ++i)
            stop.push_back (b.harmonicsOf ([i] (double p)
            {
                const double at = std::floor (p * steps[i]) / steps[i], v = 0.82 * std::sin (kTau * at) + 0.3 * std::sin (2.0 * kTau * at + 0.5);
                return std::round (v * heights[i]) / heights[i];
            }));
        return frames (48, [&] (double t)
        {
            const double at = t * 7.0;
            const size_t i = juce::jmin ((size_t) 6, (size_t) at);
            const float u = (float) (at - (double) i);
            Harmonics h;
            for (size_t k = 1; k < (size_t) kHarmonics; ++k)
            {
                h.sine[k] = stop[i].sine[k] + u * (stop[i + 1].sine[k] - stop[i].sine[k]);
                h.cosine[k] = stop[i].cosine[k] + u * (stop[i + 1].cosine[k] - stop[i].cosine[k]);
            }
            return b.from (Bench::soften (h, 70.0));
        });
    } },
    { "Open Throat", [] (Bench& b) { return frames (64, [&] (double t)
    {
        Harmonics h;
        for (int k = 1; k <= 110; ++k) h.add (k, (std::pow (throat (k * 110.0, 4.0 * t), 1.6) + 0.16 / k) * std::pow (k, -0.5) * std::exp (-k / 42.0), 1.3 * std::log ((double) k) + 0.05 * k);
        return b.from (h);
    }); } },
    { "Low Growl", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double index = 0.5 + 2.6 * std::sin (0.5 * kPi * t), jaw = 4.0 + 13.0 * std::pow (std::sin (kPi * t), 2.0) + 6.0 * t;
        auto h = b.harmonicsOf ([=] (double p) { const double x = kTau * p; return std::sin (x + index * std::sin (x) + 0.5 * index * std::sin (2.0 * x + 0.7)); });
        for (int k = 1; k < kHarmonics; ++k)
        {
            const float g = (float) (1.0 + 4.5 * hill (k, jaw, 3.0) + 2.6 * hill (k, 2.4 * jaw, 5.0));
            h.sine[(size_t) k] *= g;
            h.cosine[(size_t) k] *= g;
        }
        return b.bend (h, [t] (double x) { return std::tanh ((2.0 + 1.6 * t) * x + 0.25 * t); }, 58.0);
    }); } },
    { "Hollow Reed", [] (Bench& b) { return frames (48, [&] (double t)
    {
        const double notch = 4.6 + 15.4 * t;
        Harmonics h;
        for (int k = 1; k < 400; ++k)
            h.add (k, ((k & 1) != 0 ? 1.0 : 0.05 + 0.28 * t * t) / std::pow (k, 1.08) * (1.0 - 0.93 * hill (k, notch, 2.6)) * (1.0 + 1.4 * hill (k, notch + 6.0, 3.0)) * std::exp (-k / (24.0 + 46.0 * t)), 0.9 * std::log ((double) k));
        return b.from (h);
    }); } },
    { "Struck Wire", [] (Bench& b) { return frames (64, [&] (double t)
    {
        // a string struck at an eighth of its length, ringing out
        Harmonics h;
        for (int k = 1; k < 500; ++k) h.add (k, (std::sin (kPi * k / 7.7) + 0.25 * std::sin (kPi * k / 3.3)) / std::pow (k, 0.9) * std::exp (-k / 75.0 - std::pow (t, 1.7) * (0.17 * (k - 1) + 0.004 * k * k)), 0.8 * std::log ((double) k));
        return b.from (h);
    }); } },
    { "Sand Grain", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double at = t * 4.0, tilt = mix (1.1, 0.62, t);          // finer and finer, but never white
        const int i = juce::jmin (3, (int) at);
        const double u = ease (at - i);
        Harmonics h;
        h.add (1, mix (1.5, 0.4, t));
        h.add (2, mix (0.7, 0.4, t), 1.0);
        for (int k = 3; k < 420; ++k)
        {
            Rng from ((std::uint32_t) (k * 16 + i)), to ((std::uint32_t) (k * 16 + i + 1));
            const double a1 = from.bi(), b1 = from.bi(), a2 = to.bi(), b2 = to.bi(), level = std::pow (k, -tilt) * std::exp (-k / 330.0);
            h.sine[(size_t) k] = (float) (level * mix (a1, a2, u));
            h.cosine[(size_t) k] = (float) (level * mix (b1, b2, u));
        }
        return b.from (h);
    }); } },
    { "Comb Stack", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double teeth = 2.2 + 5.8 * t;
        Harmonics h;
        for (int k = 1; k < 500; ++k)
        {
            const double sharp = std::exp (-k / 90.0), comb = std::pow (0.5 + 0.5 * std::cos (kTau * (k - 1) / teeth), 3.0);
            h.add (k, mix (0.3, comb, sharp) * std::pow (k, -0.88) * std::exp (-k / 75.0), 0.012 * k * k);
        }
        return b.from (h);
    }); } },
    { "Soft Sync", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double ratio = 1.0 + 8.5 * t;
        return b.draw ([ratio] (double p) { return std::sin (kTau * ratio * p) * std::pow (1.0 - p, 1.15) + 0.35 * std::sin (kTau * p); });
    }); } },
    { "Torn Sync", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double ratio = 1.0 + 3.6 * t;
        return b.draw ([ratio] (double p) { const double q = ratio * p; return 1.0 - 2.0 * (q - std::floor (q)) + 0.55 * std::sin (kTau * p); }, 52.0);
    }); } },
    { "Octave Stairs", [] (Bench& b) { return frames (48, [&] (double t)
    {
        Harmonics h;
        for (int o = 0; o < 9; ++o)
        {
            h.add (1 << o, (hill (o, 0.3 + 5.2 * t, 1.6) + (o == 0 ? 0.45 : 0.0)) / (1.0 + juce::square ((1 << o) / 60.0)), 0.8 * o);
            h.add (3 << o, 0.5 * std::sin (kPi * t) * hill (o + 0.58, 0.3 + 5.2 * t, 1.4) / (1.0 + juce::square ((3 << o) / 60.0)), 0.5 * o + 1.0);
        }
        return b.from (h);
    }); } },
    { "Rubber Acid", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double cut = 1.6 * std::pow (34.0, t);
        Harmonics h;
        for (int k = 1; k < 700; ++k)
        {
            const double u = k / cut, low = 1.0 - u * u;
            h.add (k, 1.0 / k / std::sqrt (low * low + u * u / 130.0) / std::sqrt (1.0 + u * u), 0.3 * std::log ((double) k));
        }
        return b.bend (h, [] (double x) { return std::tanh (2.4 * x + 0.3); }, 80.0);
    }); } },
    { "Brass Swell", [] (Bench& b) { return frames (48, [&] (double t)
    {
        Harmonics h;
        for (int k = 1; k < 300; ++k)
            h.add (k, std::pow (k, -mix (1.7, 0.55, t)) * (1.0 + 1.3 * hill (k, 5.5 + 2.0 * t, 3.2)) * std::exp (-k / (2.2 + 34.0 * t * t)), 0.5 * kPi - 0.06 * k);
        return b.from (h);
    }); } },
    { "Bowed Edge", [] (Bench& b) { return frames (48, [&] (double t)
    {
        // a saw through a wooden body whose resonances wander
        Harmonics h;
        for (int k = 1; k < 500; ++k)
        {
            double body = 0.0;
            for (int i = 0; i < 7; ++i) body += (0.9 + 0.5 * chance (51, i)) * hill (std::log2 ((double) k), 0.9 * i + 0.8 * chance (52, i) + 0.5 * std::sin (kTau * (0.8 * t + chance (53, i))), 0.29);
            h.add (k, (0.3 + body) / std::pow (k, 1.04) * std::exp (-k / (26.0 + 60.0 * t)));
        }
        return b.from (h);
    }); } },
    { "Ring Sheet", [] (Bench& b) { return frames (64, [&] (double t)
    {
        return b.draw ([t] (double p)
        {
            const double x = kTau * p, sheet = std::sin (3.0 * x + 0.8 * t) * std::sin (10.0 * x + (0.4 + 2.2 * t) * std::sin (4.0 * x));
            return std::tanh (1.4 * (mix (1.0, 0.5, t) * std::sin (x) + mix (0.08, 1.1, t) * sheet));
        }, 64.0);
    }); } },
    { "Chip Steps", [] (Bench& b)
    {
        static constexpr int shape[6][32] = {
            { 8,9,10,11,12,13,14,15,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0,0,1,2,3,4,5,6,7 },
            { 15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
            { 15,15,15,15,15,15,15,15,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
            { 15,15,12,12,14,14,9,9,11,11,5,5,8,8,3,3,6,6,1,1,4,4,0,0,2,2,0,0,1,1,0,0 },
            { 15,2,13,4,15,6,11,8,13,2,9,4,11,1,7,3,9,0,5,2,7,1,3,0,5,2,2,1,3,0,1,0 },
            { 15,15,0,0,15,15,0,0,15,15,15,15,0,0,0,0,12,12,0,0,12,12,0,0,6,6,6,6,0,0,0,0 } };
        std::vector<Harmonics> stop;
        for (int i = 0; i < 6; ++i) stop.push_back (b.harmonicsOf ([i] (double p) { return shape[i][juce::jmin (31, (int) (p * 32.0))] / 7.5 - 1.0; }));
        return frames (41, [&] (double t)
        {
            const double at = t * 5.0;
            const size_t i = juce::jmin ((size_t) 4, (size_t) at);
            const float u = (float) (at - (double) i);
            Harmonics h;
            for (size_t k = 1; k < (size_t) kHarmonics; ++k)
            {
                h.sine[k] = stop[i].sine[k] + u * (stop[i + 1].sine[k] - stop[i].sine[k]);
                h.cosine[k] = stop[i].cosine[k] + u * (stop[i + 1].cosine[k] - stop[i].cosine[k]);
            }
            return b.from (Bench::soften (h, 110.0));
        });
    } },
    { "Leaning Sine", [] (Bench& b) { return frames (64, [&] (double t)
    {
        const double knee = 0.5 * std::pow (0.05, t);           // where the first half of the cosine is over
        // from the zero on its way up, so that a note without a random phase begins softly
        return b.draw ([=] (double at) { const double p = std::fmod (at + 0.5 * knee, 1.0), q = p < knee ? 0.5 * p / knee : 0.5 + 0.5 * (p - knee) / (1.0 - knee); return -std::cos (kTau * q); });
    }); } },
};

//==============================================================================
// Spectra
//==============================================================================
/** Partial h (1..256) at t: level and share of breath. Vowels and bodies are placed as if the fundamental were 220 Hz. */
struct Partial { double level = 0.0, breath = 0.0; };
struct SpectrumMaker { const char* name; int frames; Partial (*at) (int h, double t); };
constexpr double kSpoken = 220.0;
bool isOneOf (int h, std::initializer_list<int> list) noexcept { return std::find (list.begin(), list.end(), h) != list.end(); }

const SpectrumMaker spectrumMakers[] =
{
    { "Glass Choir", 64, [] (int h, double t) -> Partial
    {
        const double voice = throat (h * kSpoken, 1.0 + 1.3 * std::sin (kPi * t), 0.6) * std::pow (h, -0.6) * std::exp (-h / 38.0);
        const double glass = isOneOf (h, { 6, 9, 13, 16, 21, 24, 32, 37, 48 }) ? 0.2 * std::pow (0.5 + 0.5 * wander (101, h, t), 2.0) * std::exp (-h / 26.0) : 0.0;
        return { voice * (1.0 + 0.45 * wander (102, h, t)) + glass, juce::jlimit (0.04, 0.5, 0.05 + h / 100.0) * (1.0 - 0.7 * glass / (glass + voice + 1.0e-6)) };
    } },
    { "Hall Voices", 96, [] (int h, double t) -> Partial
    {
        return { throat (h * kSpoken, 2.0 - 1.9 * std::cos (kTau * t)) * std::pow (h, -0.8) * (1.0 + 0.5 * wander (111, h, t)) * std::exp (-h / 45.0), juce::jmin (0.45, 0.08 + h / 110.0) };
    } },
    { "Silk Bows", 64, [] (int h, double t) -> Partial
    {
        double body = 0.3;
        for (int i = 0; i < 6; ++i) body += hill (std::log2 ((double) h), 0.4 + 0.95 * i + 0.4 * wander (121, i, t), 0.4);
        return { body / h * std::exp (-h / (17.0 + 30.0 * t)) * (1.0 + 0.55 * wander (122, h, t)), juce::jlimit (0.03, 0.4, 0.04 + 0.12 * (1.0 - t) + h / 220.0) };
    } },
    { "Bowed Glass", 64, [] (int h, double t) -> Partial
    {
        if (! isOneOf (h, { 1, 3, 4, 7, 10, 15, 19, 26, 34, 45 })) return { 0.012 / h, 1.0 };
        return { std::pow (h, -mix (1.3, 0.62, t)) * std::exp (-h / 60.0) * std::pow (0.55 + 0.45 * wander (131, h, t), 2.0), 0.16 + 0.16 * (1.0 - t) };
    } },
    { "Bell Meadow", 64, [] (int h, double t) -> Partial
    {
        // bells tuned to the harmonics: each rings out in its own time, some are struck again half way
        if (! isOneOf (h, { 1, 2, 3, 5, 8, 11, 14, 17, 22, 27, 33, 41, 50 })) return {};
        const double fall = 1.5 + 0.24 * h, again = chance (141, h) > 0.5 ? ease ((t - 0.42) / 0.12) * std::exp (-fall * juce::jmax (0.0, t - 0.5)) : 0.0;
        return { std::pow (h, -0.5) * std::exp (-h / 45.0) * (std::exp (-fall * t) + again + 0.004), 0.015 };
    } },
    { "Night Breath", 128, [] (int h, double t) -> Partial
    {
        return { throat (h * kSpoken, 2.0 + 1.8 * std::sin (kTau * t), 0.45) * std::pow (h, -0.25) * std::exp (-h / 26.0) * (0.7 + 0.45 * wander (151, h, t)) + (h == 1 ? 0.6 : h == 2 ? 0.2 : 0.0), juce::jmin (0.94, 0.45 + 0.07 * h) };
    } },
    { "Iron Sheet", 64, [] (int h, double t) -> Partial
    {
        const double dense = chance (161, h) < 0.16 + 0.12 * (h > 20) ? 1.0 : 0.05;
        const double place = hill (std::log2 ((double) h), mix (4.3, 2.4, t), 1.35) + 0.5 * hill (h, 1.0, 1.4);
        return { dense * place * std::pow (h, -0.4) / (1.0 + juce::square (h / 50.0)) * std::pow (0.6 + 0.4 * wander (162, h, 2.0 * t), 2.0), 0.18 + 0.25 * chance (163, h) };
    } },
    { "Reed Garden", 64, [] (int h, double t) -> Partial
    {
        const double even = mix (0.12, 0.8, 0.5 - 0.5 * std::cos (kTau * t));
        return { ((h & 1) != 0 ? 1.0 : even) * std::pow (h, -0.72) * (0.5 + 1.6 * hill (h, 6.0 + 5.0 * std::sin (kPi * t), 4.0)) * std::exp (-h / 24.0), 0.05 + 0.02 * juce::jmin (12, h) };
    } },
    { "Hollow Pipe", 64, [] (int h, double t) -> Partial
    {
        const double chiff = std::exp (-9.0 * t), odd = (h & 1) != 0 ? 1.0 : 0.16;
        return { odd * std::exp (-(h - 1) / (1.7 + 2.0 * t)) + 0.09 * hill (std::log2 ((double) h), 3.6, 1.4) * (0.35 + 2.2 * chiff), h == 1 ? 0.03 + 0.5 * chiff : juce::jlimit (0.0, 0.95, 0.12 * h + chiff) };
    } },
    { "Solar Wind", 128, [] (int h, double t) -> Partial
    {
        const double x = std::log2 ((double) h), a = 1.0 + 3.7 * (0.5 - 0.5 * std::cos (kTau * t)), b = 4.6 - 2.6 * (0.5 - 0.5 * std::cos (2.0 * kTau * t));
        return { (hill (x, a, 0.42) + 0.6 * hill (x, b, 0.3)) * std::pow (h, -0.4) + 0.2 * (h == 1) + 0.1 * (h == 2), h <= 2 ? 0.1 : 0.3 + 0.5 * std::pow (std::sin (kPi * t), 2.0) };
    } },
    { "Slow Brass", 64, [] (int h, double t) -> Partial
    {
        const double blow = std::sin (kPi * juce::jmin (1.0, 1.25 * t) * 0.5), open = 1.6 + 15.0 * blow * blow;
        return { std::pow (h, -0.35) * std::exp (-h / open) * (1.0 + 0.9 * hill (h, 6.0, 3.0)) * (1.0 + 0.25 * wander (171, h, t)), 0.03 + 0.1 * (1.0 - blow) + h / 220.0 };
    } },
    { "Prism", 96, [] (int h, double t) -> Partial
    {
        // a pure chord of harmonics that climbs from one colour to the next
        static constexpr int set[5][5] = { { 1, 2, 3, 5, 8 }, { 1, 3, 5, 9, 15 }, { 1, 4, 6, 10, 15 }, { 1, 5, 7, 12, 18 }, { 1, 6, 9, 16, 24 } };
        const double at = t * 4.0;
        const int i = juce::jmin (3, (int) at);
        double level = 0.0;
        for (int n = 0; n < 5; ++n) level += ((h == set[i][n]) * std::cos (0.5 * kPi * ease (at - i)) + (h == set[i + 1][n]) * std::sin (0.5 * kPi * ease (at - i))) * std::pow (0.8, n);
        return { juce::jmin (1.2, level), 0.01 };
    } },
    { "Low Tide", 128, [] (int h, double t) -> Partial
    {
        return { std::pow (h, -1.25) * std::pow (0.6 + 0.4 * wander (181, h, t), 2.0) * (1.0 + 2.0 * hill (h, 3.0 + 9.0 * (0.5 - 0.5 * std::cos (kTau * t)), 2.0)) * std::exp (-h / 50.0), 0.06 + 0.3 * chance (182, h) };
    } },
    { "Whisper Room", 96, [] (int h, double t) -> Partial
    {
        return { throat (h * kSpoken, along (std::array<double, 7> { 2, 4, 0, 3, 1, 4, 2 }, t), 0.7) * std::pow (h, -0.1) * std::exp (-h / 24.0) * hill (std::log2 (h + 0.5), 3.6, 3.2) * (1.0 + 0.4 * wander (185, h, t)), 1.0 };
    } },
    { "Frozen Keys", 64, [] (int h, double t) -> Partial
    {
        return { std::abs (std::sin (kPi * h * 0.123) + 0.05) * std::pow (h, -0.75) * std::exp (-h / 22.0 - t * (0.24 * (h - 1) + 0.01 * h * h)) * (1.0 + 0.3 * wander (191, h, t)), 0.02 + 0.35 * std::exp (-14.0 * t) };
    } },
    { "Octave Lights", 64, [] (int h, double t) -> Partial
    {
        double level = 0.0;
        for (int o = 0; o < 8; ++o) { if (h == 1 << o) level += hill (o, 4.7 * t, 1.5); if (h == 3 << o) level += 0.45 * hill (o + 0.6, 4.7 * (1.0 - t), 1.2); }
        return { level / (1.0 + juce::square (h / 48.0)) + 0.35 * (h == 1), 0.04 };
    } },
};

std::shared_ptr<const Spectrum> makeSpectrum (const SpectrumMaker& m)
{
    auto s = std::make_shared<Spectrum>();
    s->name = m.name;
    s->numFrames = m.frames;
    s->magnitude.resize ((size_t) (m.frames * Spectrum::kPartials));
    s->noise.resize (s->magnitude.size());
    for (int f = 0; f < m.frames; ++f)
    {
        const size_t row = (size_t) (f * Spectrum::kPartials);
        double power = 1.0e-12;
        for (int k = 0; k < Spectrum::kPartials; ++k)
        {
            const auto p = m.at (k + 1, (double) f / (m.frames - 1));
            s->magnitude[row + (size_t) k] = (float) juce::jmax (0.0, p.level);
            s->noise[row + (size_t) k] = (float) juce::jlimit (0.0, 1.0, p.breath);
            power += juce::square ((double) s->magnitude[row + (size_t) k]);
        }
        const float g = (float) (1.0 / std::sqrt (power));
        for (int k = 0; k < Spectrum::kPartials; ++k)
        {
            auto& v = s->magnitude[row + (size_t) k];
            v = v * g < 1.0e-5f ? 0.0f : v * g;
        }
    }
    return s;
}

//==============================================================================
// Recordings
//==============================================================================
constexpr double kRate = 48000.0;
constexpr double kC4 = 261.6255653;
constexpr int kStep = 32;                       // samples between two values of anything that moves
using Type = st::dsp::BiquadType;
using Room = st::dsp::Reverb::Type;

/** Straight lines (with soft corners) through { seconds, value }. */
double path (double s, std::initializer_list<std::pair<double, double>> points) noexcept
{
    auto last = *points.begin();
    if (s <= last.first) return last.second;
    for (auto& p : points)
    {
        if (s < p.first) return mix (last.second, p.second, ease ((s - last.first) / (p.first - last.first)));
        last = p;
    }
    return last.second;
}

/** A stereo recording in the making. */
struct Take
{
    std::vector<float> l, r;
    explicit Take (double seconds) : l ((size_t) (seconds * kRate)), r (l.size()) {}
    int size() const noexcept { return (int) l.size(); }

    void add (const Take& o, float gain) noexcept { for (size_t i = 0; i < juce::jmin (l.size(), o.l.size()); ++i) { l[i] += gain * o.l[i]; r[i] += gain * o.r[i]; } }
    void eq (Type type, double hz, double q, double db = 0.0)
    {
        st::dsp::Biquad f;
        f.prepare (2);
        f.setParameters (type, kRate, hz, q, db);
        f.process (l.data(), r.data(), size());
    }
    /** gain (seconds), read every kStep samples */
    template <typename F> void shape (F&& gain)
    {
        float g = (float) gain (0.0);
        for (int at = 0; at < size(); at += kStep)
        {
            const int n = juce::jmin (kStep, size() - at);
            const float step = ((float) gain ((at + n) / kRate) - g) / (float) n;
            for (int i = 0; i < n; ++i) { g += step; l[(size_t) (at + i)] *= g; r[(size_t) (at + i)] *= g; }
        }
    }
    float peak() const noexcept { float p = 1.0e-9f; for (size_t i = 0; i < l.size(); ++i) p = juce::jmax (p, std::abs (l[i]), std::abs (r[i])); return p; }
    /** To this peak, then through a curve that rounds the tops. */
    void warm (float drive, float lean = 0.0f)
    {
        const float g = drive / peak(), rest = std::tanh (lean);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = std::tanh (g * l[i] + lean) - rest; r[i] = std::tanh (g * r[i] + lean) - rest; }
    }
    void room (Room type, double decay, double size01, double tone, double predelayMs, double wetGain, double dryGain = 1.0)
    {
        st::dsp::Reverb reverb;
        reverb.setTypes ({ type });
        reverb.setParams ({ type, (float) decay, (float) size01, (float) predelayMs, (float) tone, 1.0f, 0.3f });
        reverb.prepare (kRate, 1, 1024);
        reverb.reset();
        std::array<float, 1024> wl {}, wr {};
        for (int at = 0; at < size(); at += 1024)
        {
            const int n = juce::jmin (1024, size() - at);
            reverb.process (l.data() + at, r.data() + at, wl.data(), wr.data(), n);
            for (int i = 0; i < n; ++i)
            {
                l[(size_t) (at + i)] = (float) dryGain * l[(size_t) (at + i)] + (float) wetGain * wl[(size_t) i];
                r[(size_t) (at + i)] = (float) dryGain * r[(size_t) (at + i)] + (float) wetGain * wr[(size_t) i];
            }
        }
    }
    /** Runs unevenly like a worn machine: slow and fast swings in cents. */
    void wobble (double slowCents, double fastCents, std::uint32_t seed)
    {
        // how far the tape is ahead, in samples: the integral of the speed error
        const auto a = l, b = r;
        Rng rng (seed);
        const double w1 = kTau * 0.55, w2 = kTau * 1.31, w3 = kTau * 7.3, p1 = rng.in (0, kTau), p2 = rng.in (0, kTau), p3 = rng.in (0, kTau);
        const double cent = kRate * 0.00057779, a1 = slowCents * cent / w1, a2 = 0.5 * slowCents * cent / w2, a3 = fastCents * cent / w3;
        const double rest = a1 + a2 + a3 + 3.0;
        auto lag = [&] (int i) { const double s = i / kRate; return rest + a1 * std::sin (w1 * s + p1) + a2 * std::sin (w2 * s + p2) + a3 * std::sin (w3 * s + p3) * (0.7 + 0.3 * std::sin (2.1 * s)); };
        double now = lag (0);
        for (int at = 0; at < size(); at += kStep)
        {
            const int n = juce::jmin (kStep, size() - at);
            const double step = (lag (at + n) - now) / n;
            for (int i = 0; i < n; ++i, now += step)
            {
                const double x = at + i - now;
                const int k = (int) std::floor (x);
                const float u = (float) (x - k);
                auto read = [&] (const std::vector<float>& v)
                {
                    auto s = [&] (int d) { const int j = k + d; return j >= 0 && j < (int) v.size() ? v[(size_t) j] : 0.0f; };
                    const float m = s (-1), c = s (0), d = s (1), e = s (2);
                    return c + 0.5f * u * (d - m + u * (2.0f * m - 5.0f * c + 4.0f * d - e + u * (3.0f * (c - d) + e - m)));
                };
                l[(size_t) (at + i)] = read (a);
                r[(size_t) (at + i)] = read (b);
            }
        }
    }
    /** Without DC and rumble, ends faded, peak at -3 dBFS. */
    std::shared_ptr<const SampleData> finish (int root, double fadeIn, double fadeOut)
    {
        eq (Type::highPass, 22.0, 0.7071);
        const int in = juce::jmax (1, (int) (fadeIn * kRate)), out = juce::jmax (1, (int) (fadeOut * kRate));
        for (int i = 0; i < size(); ++i)
        {
            const float g = (float) (ease ((double) i / in) * ease ((double) (size() - 1 - i) / out));
            l[(size_t) i] *= g;
            r[(size_t) i] *= g;
        }
        const float g = 0.7079f / peak();
        auto s = std::make_shared<SampleData>();
        s->root = root;
        s->sampleRate = kRate;
        s->audio.setSize (2, size());
        for (int i = 0; i < size(); ++i) { s->audio.setSample (0, i, g * l[(size_t) i]); s->audio.setSample (1, i, g * r[(size_t) i]); }
        s->measure();
        return s;
    }
};

std::pair<float, float> placed (double pan, double gain) noexcept
{
    const double a = (juce::jlimit (-1.0, 1.0, pan) + 1.0) * 0.25 * kPi;
    return { (float) (gain * std::cos (a) * 1.41421356), (float) (gain * std::sin (a) * 1.41421356) };
}

/** Something struck: a sine that dies away, down 60 dB after `t60` seconds. */
void ring (Take& t, double start, double hz, double t60, double gain, double pan, double phase = 0.0)
{
    if (hz > 20000.0 || hz < 8.0) return;
    constexpr int lanes = 8;
    const int from = (int) (start * kRate), blocks = juce::jmin (t.size() - from, (int) (1.6 * t60 * kRate)) / lanes;
    const double w = kTau * hz / kRate, d = -6.907755 / (t60 * kRate);
    const auto [gl, gr] = placed (pan, gain);
    float c[lanes], s[lanes];
    for (int j = 0; j < lanes; ++j) { const double e = std::exp (d * j); c[j] = (float) (e * std::cos (w * j + phase)); s[j] = (float) (e * std::sin (w * j + phase)); }
    const float tc = (float) (std::exp (d * lanes) * std::cos (w * lanes)), ts = (float) (std::exp (d * lanes) * std::sin (w * lanes));
    float* l = t.l.data() + from;
    float* r = t.r.data() + from;
    for (int b = 0; b < blocks; ++b, l += lanes, r += lanes)
        for (int j = 0; j < lanes; ++j)
        {
            l[j] += gl * s[j];
            r[j] += gr * s[j];
            const float n = c[j] * tc - s[j] * ts;
            s[j] = s[j] * tc + c[j] * ts;
            c[j] = n;
        }
}

/** A tone made of air: noise through a resonance `width` Hz wide, rms = gain (seconds). */
template <typename F> void breathe (Take& t, double hz, double width, double pan, std::uint32_t seed, F&& gain)
{
    if (hz > 20000.0) return;
    Rng rng (seed);
    const double rr = std::exp (-kPi * width / kRate), a1 = 2.0 * rr * std::cos (kTau * hz / kRate), a2 = -rr * rr;
    const double power = (1.0 - a2) / ((1.0 + a2) * ((1.0 - a2) * (1.0 - a2) - a1 * a1));
    const double in = std::sqrt (3.0 / power);
    const auto [gl, gr] = placed (pan, 1.0);
    double y1 = 0.0, y2 = 0.0;
    for (int i = 0; i < 2000; ++i) { const double y = in * rng.bi() + a1 * y1 + a2 * y2; y2 = y1; y1 = y; }
    float g = (float) gain (0.0);
    for (int at = 0; at < t.size(); at += kStep)
    {
        const int n = juce::jmin (kStep, t.size() - at);
        const float step = ((float) gain ((at + n) / kRate) - g) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const double y = in * rng.bi() + a1 * y1 + a2 * y2;
            y2 = y1;
            y1 = y;
            g += step;
            t.l[(size_t) (at + i)] += gl * g * (float) y;
            t.r[(size_t) (at + i)] += gr * g * (float) y;
        }
    }
}

/** White noise, different left and right (`apart` 0..1), rms = gain (seconds). */
template <typename F> void hiss (Take& t, std::uint32_t seed, float apart, F&& gain)
{
    Rng rng (seed);
    float g = (float) gain (0.0) * 1.732f;
    for (int at = 0; at < t.size(); at += kStep)
    {
        const int n = juce::jmin (kStep, t.size() - at);
        const float step = ((float) gain ((at + n) / kRate) * 1.732f - g) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float a = rng.bi(), b = rng.bi();
            g += step;
            t.l[(size_t) (at + i)] += g * a;
            t.r[(size_t) (at + i)] += g * (a + apart * (b - a));
        }
    }
}

/** One player holding a note: a cycle read at a pitch that is never quite still. */
struct Player
{
    double hz = kC4, cents = 0.0, vibratoHz = 5.2, vibratoCents = 0.0, vibratoFrom = 0.4, driftCents = 3.0, roughCents = 0.0, gain = 1.0, pan = 0.0;
};
template <typename F> void play (Take& t, const Wavetable& wave, const Player& p, std::uint32_t seed, F&& gain)
{
    Rng rng (seed);
    const double d1 = rng.in (0.13, 0.31), d2 = rng.in (0.4, 0.9), p1 = rng.in (0.0, kTau), p2 = rng.in (0.0, kTau), pv = rng.in (0.0, kTau);
    const double base = p.hz * std::exp2 (p.cents / 1200.0) / kRate;
    const float* cycle = wave.cycle (0, Wavetable::levelFor (base * 1.05));
    const auto [gl, gr] = placed (p.pan, p.gain);
    double phase = rng.uni(), rough = 0.0;
    float g = (float) gain (0.0);
    for (int at = 0; at < t.size(); at += kStep)
    {
        const double s = at / kRate;
        const int n = juce::jmin (kStep, t.size() - at);
        rough += 0.06 * (p.roughCents * 4.0 * rng.bi() - rough);
        const double vibrato = p.vibratoCents * ease ((s - p.vibratoFrom) / 0.8) * std::sin (kTau * p.vibratoHz * s + 0.8 * std::sin (kTau * d1 * s) + pv);
        const double cents = vibrato + rough + p.driftCents * (0.6 * std::sin (kTau * d1 * s + p1) + 0.4 * std::sin (kTau * d2 * s + p2));
        const double inc = base * (1.0 + 0.00057779 * cents) * Wavetable::kSize;
        const float target = (float) (gain ((at + n) / kRate) * (1.0 + 0.004 * vibrato)), step = (target - g) / (float) n;
        double x = phase * Wavetable::kSize;
        for (int i = 0; i < n; ++i)
        {
            const int k = (int) x;
            const float u = (float) (x - k), v = cycle[k] + u * (cycle[k + 1] - cycle[k]);
            g += step;
            t.l[(size_t) (at + i)] += gl * g * v;
            t.r[(size_t) (at + i)] += gr * g * v;
            x += inc;
            if (x >= Wavetable::kSize) x -= Wavetable::kSize;
        }
        phase = x / Wavetable::kSize;
    }
}
/** A cycle to play from the level of each harmonic. */
template <typename F> std::shared_ptr<const Wavetable> cycleOf (int count, F&& level)
{
    Bench b;
    Harmonics h;
    for (int k = 1; k <= count; ++k) h.add (k, level (k), 0.4 * std::log ((double) k));
    return Wavetable::build ({}, { b.from (h) });
}

/** Resonances that move: four band-passes side by side over what the throat (or a body) is given. */
template <typename F> void formants (Take& t, F&& set)
{
    struct Band { double hz, q, gain; };
    std::array<st::dsp::Svf, 4> bank;
    for (auto& f : bank) { f.prepare (kRate, 2); f.setMode (st::dsp::SvfMode::bandPass); }
    std::array<Band, 4> bands {};
    std::array<float, 128> l {}, r {}, sl {}, sr {};
    for (int at = 0; at < t.size(); at += 128)
    {
        const int n = juce::jmin (128, t.size() - at);
        set (at / kRate, bands);
        sl.fill (0.0f);
        sr.fill (0.0f);
        for (size_t b = 0; b < 4; ++b)
        {
            bank[b].setParameters (st::dsp::SvfMode::bandPass, bands[b].hz, bands[b].q);
            std::copy_n (t.l.data() + at, n, l.data());
            std::copy_n (t.r.data() + at, n, r.data());
            bank[b].process (l.data(), r.data(), n);
            for (size_t i = 0; i < (size_t) n; ++i) { sl[i] += (float) bands[b].gain * l[i]; sr[i] += (float) bands[b].gain * r[i]; }
        }
        std::copy_n (sl.data(), n, t.l.data() + at);
        std::copy_n (sr.data(), n, t.r.data() + at);
    }
}
/** A filter whose corner moves with time. */
template <typename F> void sweep (Take& t, st::dsp::SvfMode mode, double q, F&& hz)
{
    st::dsp::Svf f;
    f.prepare (kRate, 2);
    for (int at = 0; at < t.size(); at += kStep)
    {
        f.setParameters (mode, juce::jlimit (20.0, 20000.0, (double) hz (at / kRate)), q);
        f.process (t.l.data() + at, t.r.data() + at, juce::jmin (kStep, t.size() - at));
    }
}

using Recording = std::shared_ptr<const SampleData>;
struct SampleMaker { const char* name; Recording (*make)(); };
const SampleMaker sampleMakers[] =
{
    { "Felt Room", []
    {
        Take t (6.0);
        for (int n = 1; n <= 26; ++n)
        {
            const double hz = n * kC4 * std::sqrt ((1.0 + 0.00042 * n * n) / 1.00042);
            const double level = (std::abs (std::sin (kPi * n * 0.118)) + 0.03) / std::pow (n, 0.6) * std::exp (-std::pow (n / 4.3, 1.2));
            const double t60 = 8.5 / (1.0 + 0.17 * n + 0.024 * n * n), side = n % 2 == 0 ? 0.22 : -0.16;
            const double phase = 1.2 * n * n;                   // in step they would make a peak that is 3 dB higher and no louder
            // three strings, not quite in tune: the first drop is quick, what is left beats and hangs on
            ring (t, 0.004, hz * 0.99968, 0.4 * t60, 0.55 * level, side - 0.15, phase);
            ring (t, 0.004, hz * 1.00006, t60, 0.42 * level, side, phase);
            ring (t, 0.004, hz * 1.00041, 1.25 * t60, 0.24 * level, side + 0.2, phase);
        }
        t.shape ([] (double s) { return 1.0 - std::exp (-juce::jmax (0.0, s - 0.003) / 0.0032); });
        for (int i = 0; i < 9; ++i)                             // the wood under the keys
        {
            static constexpr double hz[9] = { 58, 97, 131, 176, 223, 318, 437, 611, 905 };
            ring (t, 0.002, hz[i], 0.16 - 0.012 * i, 0.075 / (1.0 + 0.35 * i), 0.5 * (chance (201, i) - 0.5), kTau * chance (202, i));
        }
        Take felt (6.0);
        hiss (felt, 203, 0.6f, [] (double s) { return 0.05 * std::exp (-juce::jmax (0.0, s - 0.004) / 0.011) * ease (s / 0.004) + 0.00022; });
        felt.eq (Type::lowPass, 1300.0, 0.7);
        felt.eq (Type::highPass, 180.0, 0.7);
        t.add (felt, 1.0f);
        t.eq (Type::peak, 190.0, 0.8, 2.5);
        t.eq (Type::peak, 850.0, 1.0, -2.0);
        t.eq (Type::highShelf, 4200.0, 0.7, -4.0);
        t.warm (0.55f, 0.08f);
        t.room (Room::room, 1.0, 0.5, -0.3, 9.0, 0.42);
        return t.finish (60, 0.001, 1.2);
    } },
    { "Dust", []
    {
        // a chord of air over C, each partial coming and going by itself, with specks in front of it
        Take t (6.0);
        static constexpr double partial[] = { 0.5, 1, 1, 1.5, 2, 2, 3, 3, 4, 4, 5, 6, 8, 9, 10, 12, 15, 16, 20, 24 };
        int i = 0;
        for (double p : partial)
        {
            const int k = i++;
            const double level = 0.3 / std::pow (p + 0.4, 0.95), hz = kC4 * p * std::exp2 ((chance (211, k) - 0.5) * 9.0 / 1200.0);
            breathe (t, hz, 1.1 + 0.45 * p, 1.7 * (chance (212, k) - 0.5), (std::uint32_t) (2130 + k), [=] (double s) { return level * std::pow (0.5 + 0.5 * wander (214, k, s / 6.0), 1.6); });
        }
        Take air (6.0);
        hiss (air, 215, 1.0f, [] (double s) { return 0.06 * (0.65 + 0.35 * wander (216, 0, s / 6.0)); });
        sweep (air, st::dsp::SvfMode::bandPass, 1.0, [] (double s) { return 1250.0 * std::exp2 (1.0 * wander (217, 0, s / 6.0)); });
        t.add (air, 1.0f);
        Rng rng (218);
        for (double s = 0.02; s < 5.6; s += 0.012 + 0.09 * rng.uni() * rng.uni())
        {
            const double size = std::pow (rng.uni(), 3.0);
            const bool tuned = rng.uni() < 0.6;                 // specks of the same air: most of them ring in the chord
            const double hz = tuned ? kC4 * (3 + (int) (rng.uni() * 10.0f)) : rng.in (600.0, 4000.0);
            const double t60 = tuned ? rng.in (0.08, 0.5) : rng.in (0.006, 0.025), pan = 1.8 * (rng.uni() - 0.5), phase = rng.in (0.0, 1.2);
            ring (t, s, hz, t60, (0.04 + 0.32 * size) * std::sqrt (kC4 * 4.0 / hz), pan, phase);
        }
        t.warm (1.1f, 0.08f);
        t.room (Room::hall, 2.8, 0.7, -0.25, 12.0, 0.55, 0.85);
        t.eq (Type::peak, 260.0, 0.7, 2.0);
        t.eq (Type::lowPass, 8500.0, 0.6);
        return t.finish (60, 0.12, 0.5);
    } },
    { "Tape Strings", []
    {
        Take t (6.0);
        const auto saw = cycleOf (700, [] (int k) { return 1.0 / k / (1.0 + k / 180.0); });
        Rng rng (221);
        auto bow = [] (double s) { return path (s, { { 0.0, 0.0 }, { 0.16, 0.55 }, { 0.6, 1.0 }, { 2.4, 0.86 }, { 5.0, 0.9 }, { 5.9, 0.0 } }); };
        for (int i = 0; i < 13; ++i)
        {
            Player p;
            const int part = i < 3 ? 0 : i < 9 ? 1 : 2;         // celli, violas, violins
            p.hz = kC4 * (part == 0 ? 0.5 : part == 1 ? 1.0 : 2.0);
            p.cents = rng.in (-9.0, 9.0);
            p.vibratoHz = rng.in (4.7, 6.2);
            p.vibratoCents = rng.in (7.0, 15.0);
            p.vibratoFrom = rng.in (0.2, 0.7);
            p.driftCents = 5.0;
            p.roughCents = 2.6;
            p.gain = part == 0 ? 0.55 : part == 1 ? 0.5 : 0.34;
            p.pan = rng.in (-0.85, 0.85);
            const double late = rng.in (0.0, 0.07);
            play (t, *saw, p, (std::uint32_t) (2220 + i), [=] (double s) { return bow (s - late); });
        }
        Take rosin (6.0);
        hiss (rosin, 224, 0.9f, [&] (double s) { return 0.032 * bow (s) * (1.0 + 1.5 * std::exp (-s / 0.12)); });
        rosin.eq (Type::bandPass, 2500.0, 0.8);
        t.add (rosin, 1.0f);
        t.eq (Type::peak, 290.0, 1.4, 3.0);
        t.eq (Type::peak, 520.0, 2.0, 2.5);
        t.eq (Type::peak, 1150.0, 1.6, -2.5);
        t.eq (Type::peak, 2400.0, 1.0, 2.0);
        t.eq (Type::lowPass, 5600.0, 0.6);
        t.warm (0.8f, 0.1f);
        t.wobble (5.0, 1.6, 225);
        t.eq (Type::peak, 85.0, 0.9, 1.5);
        t.eq (Type::lowPass, 7000.0, 0.7);
        Take noise (6.0);
        hiss (noise, 226, 1.0f, [] (double) { return 0.003; });
        noise.eq (Type::bandPass, 1400.0, 0.4);
        t.add (noise, 1.0f);
        t.room (Room::chamber, 1.7, 0.6, -0.15, 16.0, 0.4, 0.9);
        return t.finish (60, 0.004, 0.35);
    } },
    { "Vinyl Haze", []
    {
        // three turns of an old record: what turns with it comes back, the rest does not
        constexpr double turn = 1.8;
        Take t (3.0 * turn);
        hiss (t, 231, 0.75f, [] (double s) { return 0.017 * (1.0 + 0.3 * std::sin (kTau * s / turn) + 0.12 * std::sin (3.0 * kTau * s / turn + 1.0)); });
        t.eq (Type::highPass, 180.0, 0.6);
        t.eq (Type::lowPass, 3800.0, 0.6);
        t.eq (Type::peak, 900.0, 0.6, 4.0);
        Take low (3.0 * turn);
        hiss (low, 232, 1.0f, [] (double s) { return 0.26 * (1.0 + 0.5 * std::sin (kTau * s / turn + 2.0)); });
        low.eq (Type::lowPass, 70.0, 0.9);
        low.eq (Type::lowPass, 110.0, 0.7);
        t.add (low, 1.0f);
        Rng rng (233);
        auto speck = [&] (double s, double size, double pan)
        {
            if (s >= 3.0 * turn - 0.05) return;
            const double hz = rng.in (900.0, 3900.0), phase = rng.in (0.0, kTau);
            ring (t, s, hz, rng.in (0.002, 0.008), 0.8 * size, pan, phase);
            ring (t, s, rng.in (220.0, 600.0), 0.016, 0.45 * size, pan, phase);
        };
        for (double s = 0.01; s < 3.0 * turn; s += 0.004 + 0.075 * rng.uni() * rng.uni())
        {
            const double size = 0.015 + 0.12 * std::pow (rng.uni(), 4.0), pan = 1.6 * (rng.uni() - 0.5);
            speck (s, size, pan);
        }
        for (int k = 0; k < 9; ++k)
        {
            const double place = rng.in (0.05, turn - 0.05), size = rng.in (0.1, 0.34), pan = rng.in (-0.7, 0.7);
            for (int n = 0; n < 3; ++n) speck (place + n * turn, size * rng.in (0.7, 1.0), pan);
        }
        // the end of a song that never quite stops
        static constexpr double chord[] = { 0.5, 1.0, 1.4983, 1.8877, 2.2449 };
        for (int k = 0; k < 5; ++k)
            for (int h = 1; h <= 4; ++h)
                breathe (t, h * kC4 * chord[k], 1.6 + 0.8 * h, 1.2 * (chance (234, 5 * h + k) - 0.5), (std::uint32_t) (2350 + 5 * h + k), [k, h] (double s) { return 0.021 / std::pow (h, 1.5) * (0.75 + 0.5 * wander (236, 5 * h + k, s / (3.0 * turn))); });
        t.warm (4.2f);                                          // the loud specks no more than 10 dB above the rest
        t.eq (Type::lowPass, 7500.0, 0.6);
        t.wobble (7.0, 1.0, 237);
        t.room (Room::ambience, 0.5, 0.3, -0.2, 0.0, 0.2);
        return t.finish (60, 0.02, 0.05);
    } },
    { "Temple Bells", []
    {
        Take t (6.0);
        struct Mode { double ratio, level, t60, split; };
        static constexpr Mode modes[] = { { 0.5, 0.42, 14.0, 0.35 }, { 1.0, 0.8, 9.0, 0.6 }, { 1.189, 0.6, 7.0, 0.9 }, { 1.5, 0.32, 5.0, 0.7 }, { 2.0, 0.9, 5.5, 1.1 }, { 2.51, 0.3, 3.2, 1.9 },
                                          { 2.66, 0.28, 2.9, 1.4 }, { 3.01, 0.42, 2.6, 1.6 }, { 4.17, 0.34, 1.8, 2.3 }, { 5.43, 0.26, 1.2, 2.7 }, { 6.79, 0.2, 0.85, 3.4 }, { 8.21, 0.15, 0.6, 4.1 },
                                          { 9.7, 0.11, 0.45, 4.0 }, { 11.3, 0.08, 0.33, 5.0 }, { 14.1, 0.05, 0.24, 6.0 } };
        int i = 0;
        for (auto& m : modes)
        {
            const double pan = 1.1 * (chance (241, i) - 0.5);
            ring (t, 0.003, m.ratio * kC4 - 0.5 * m.split, m.t60, 0.6 * m.level, pan - 0.25, 0.4);
            ring (t, 0.003, m.ratio * kC4 + 0.5 * m.split, 0.85 * m.t60, 0.45 * m.level, pan + 0.25, 0.4 + chance (242, i));
            // a smaller one far behind, a moment later
            ring (t, 1.62, 2.0 * m.ratio * kC4, 0.6 * m.t60, 0.07 * m.level, 0.7, chance (243, i));
            ++i;
        }
        Take strike (6.0);
        hiss (strike, 244, 0.5f, [] (double s) { return 0.24 * std::exp (-s / 0.007) * ease (s / 0.0015); });
        strike.eq (Type::bandPass, 1900.0, 0.8);
        t.add (strike, 1.0f);
        t.warm (0.5f);
        t.room (Room::hall, 3.4, 0.8, -0.05, 24.0, 0.45);
        return t.finish (60, 0.0008, 1.6);
    } },
    { "Night Flute", []
    {
        Take t (5.0);
        Take breath (5.0);
        const auto wave = cycleOf (12, [] (int k) { static constexpr double level[12] = { 1, 0.36, 0.2, 0.05, 0.045, 0.02, 0.012, 0.006, 0.004, 0.002, 0.001, 0.001 }; return level[k - 1]; });
        auto blow = [] (double s) { return path (s, { { 0.0, 0.0 }, { 0.05, 0.35 }, { 0.22, 1.0 }, { 1.2, 0.85 }, { 3.2, 0.95 }, { 4.7, 0.0 } }); };
        Player p;
        p.vibratoHz = 5.1; p.vibratoCents = 11.0; p.vibratoFrom = 0.7; p.driftCents = 4.0; p.roughCents = 1.6; p.gain = 0.5;
        play (t, *wave, p, 251, blow);
        for (int h = 1; h <= 7; ++h)                            // the breath takes the colour of the tube
            breathe (breath, h * kC4, 26.0 + 16.0 * h, 0.3 * (h % 2 == 0 ? 1 : -1), (std::uint32_t) (2520 + h), [=] (double s) { return 0.05 / std::pow (h, 0.55) * blow (s) * (1.0 + 2.4 * std::exp (-s / 0.05)); });
        Take air (5.0);
        hiss (air, 253, 0.7f, [&] (double s) { return 0.10 * blow (s) * (1.0 + 2.5 * std::exp (-s / 0.04)) * (0.85 + 0.15 * std::sin (kTau * 5.1 * s)); });
        air.eq (Type::bandPass, 1700.0, 0.6);
        air.eq (Type::highPass, 600.0, 0.7);
        air.eq (Type::lowPass, 5000.0, 0.7);
        t.add (air, 0.42f);
        breath.eq (Type::highPass, 210.0, 0.8);
        t.add (breath, 1.0f);
        t.warm (0.6f, 0.06f);
        t.room (Room::hall, 2.4, 0.6, -0.2, 20.0, 0.42);
        return t.finish (60, 0.002, 0.5);
    } },
    { "Nylon Garden", []
    {
        Take t (4.0);
        for (int n = 1; n <= 34; ++n)
        {
            const double hz = n * kC4 * std::sqrt (1.0 + 0.00006 * n * n), level = (std::sin (kPi * n * 0.19) + 0.35 * std::sin (kPi * n * 0.243)) / std::pow (n, 0.95) * std::exp (-n / 11.0);
            const double t60 = 3.6 / (1.0 + 0.2 * n + 0.016 * n * n);
            ring (t, 0.006, hz, t60, 0.6 * level, -0.12);       // up and down, along the top
            ring (t, 0.006, hz * 1.0004, 0.45 * t60, 0.5 * level, 0.16, 0.2);
        }
        for (int i = 0; i < 6; ++i)
        {
            static constexpr double hz[6] = { 103, 198, 247, 392, 530, 720 }, level[6] = { 0.16, 0.13, 0.07, 0.05, 0.035, 0.02 };
            ring (t, 0.006, hz[i], 0.24 - 0.025 * i, level[i], 0.4 * (chance (261, i) - 0.5), 0.3);
        }
        Take nail (4.0);
        hiss (nail, 262, 0.3f, [] (double s) { return s < 0.006 ? 0.035 * ease (s / 0.004) : 0.10 * std::exp (-(s - 0.006) / 0.0022); });
        nail.eq (Type::bandPass, 3400.0, 0.7);
        t.add (nail, 1.0f);
        t.eq (Type::peak, 210.0, 1.2, 3.0);
        t.eq (Type::highShelf, 5000.0, 0.7, -2.0);
        t.warm (0.5f, 0.05f);
        t.room (Room::room, 0.8, 0.4, 0.0, 6.0, 0.32);
        return t.finish (60, 0.0008, 0.9);
    } },
    { "Thumb Piano", []
    {
        Take t (3.5);
        struct Mode { double ratio, level, t60; };
        static constexpr Mode modes[] = { { 1.0, 1.0, 2.1 }, { 2.0, 0.10, 0.9 }, { 3.02, 0.05, 0.6 }, { 5.43, 0.30, 0.42 }, { 6.27, 0.14, 0.3 }, { 11.9, 0.08, 0.13 }, { 14.8, 0.07, 0.1 }, { 24.6, 0.03, 0.05 } };
        int i = 0;
        for (auto& m : modes)
        {
            ring (t, 0.002, m.ratio * kC4 * 0.9994, m.t60, 0.55 * m.level, -0.2, 0.2 * i);
            ring (t, 0.002, m.ratio * kC4 * 1.0008, 0.7 * m.t60, 0.45 * m.level, 0.25, 0.3 * i);
            ring (t, 0.004, 2.0 * m.ratio * kC4 * 1.002, 0.5 * m.t60, 0.035 * m.level, 0.6);     // the neighbour answers
            ++i;
        }
        // a loose ring on the tine buzzes while it swings far enough
        Take buzz (3.5);
        hiss (buzz, 271, 0.5f, [] (double) { return 0.3; });
        for (int k = 0; k < buzz.size(); ++k)
        {
            const double s = k / kRate, swing = std::exp (-s / 0.2) * std::sin (kTau * kC4 * s) - 0.22;
            const float g = (float) (juce::jmax (0.0, swing) * std::exp (-s / 0.35));
            buzz.l[(size_t) k] *= g;
            buzz.r[(size_t) k] *= g;
        }
        buzz.eq (Type::bandPass, 3100.0, 1.0);
        t.add (buzz, 0.45f);
        for (int k = 0; k < 5; ++k)
        {
            static constexpr double hz[5] = { 122, 187, 341, 505, 830 };
            ring (t, 0.0, hz[k], 0.09 - 0.01 * k, 0.17 / (1 + k), 0.5 * (chance (272, k) - 0.5), 0.5);
        }
        t.warm (0.6f, 0.05f);
        t.room (Room::chamber, 1.3, 0.35, 0.05, 5.0, 0.34);
        return t.finish (60, 0.0006, 0.9);
    } },
    { "Far Choir", []
    {
        Take t (6.0);
        const auto folds = cycleOf (260, [] (int k) { return std::pow (k, -1.25) * std::exp (-k / 130.0); });
        auto sing = [] (double s) { return path (s, { { 0.0, 0.0 }, { 0.5, 0.8 }, { 1.4, 1.0 }, { 4.9, 0.92 }, { 5.95, 0.0 } }); };
        Rng rng (281);
        for (int group = 0; group < 2; ++group)                 // low voices, high voices: each group has a throat of its own size
        {
            Take voices (6.0);
            for (int i = 0; i < 7; ++i)
            {
                Player p;
                p.hz = kC4 * (group == 0 ? (i < 3 ? 0.5 : 1.0) : (i < 5 ? 1.0 : 2.0));
                p.cents = rng.in (-11.0, 11.0);
                p.vibratoHz = rng.in (4.6, 6.1);
                p.vibratoCents = rng.in (10.0, 24.0) * (group == 0 ? 0.6 : 1.0);
                p.vibratoFrom = rng.in (0.3, 1.2);
                p.driftCents = 8.0;
                p.roughCents = 3.0;
                p.pan = rng.in (-0.9, 0.9);
                p.gain = 0.3;
                const double late = rng.in (0.0, 0.16);
                play (voices, *folds, p, (std::uint32_t) (2820 + 10 * group + i), [=] (double s) { return sing (s - late); });
            }
            hiss (voices, (std::uint32_t) (283 + group), 1.0f, [&] (double s) { return 0.02 * sing (s); });
            const double size = group == 0 ? 0.94 : 1.12;
            formants (voices, [size] (double s, auto& b)
            {
                const double open = 0.5 - 0.5 * std::cos (kTau * juce::jlimit (0.0, 1.0, (s - 0.2) / 5.6));     // oo .. ah .. oo
                b[0] = { size * mix (340.0, 690.0, open), 5.0, 1.0 };
                b[1] = { size * mix (820.0, 1130.0, open), 8.0, mix (0.5, 0.85, open) };
                b[2] = { size * mix (2350.0, 2600.0, open), 12.0, mix (0.28, 0.6, open) };
                b[3] = { size * 3450.0, 12.0, mix (0.2, 0.5, open) };
            });
            t.add (voices, group == 0 ? 1.0f : 0.8f);
        }
        t.warm (0.6f);
        t.room (Room::cathedral, 4.2, 0.8, -0.15, 30.0, 0.75, 0.6);
        return t.finish (60, 0.01, 0.6);
    } },
    { "Deep Current", []
    {
        Take t (6.0);
        const double low = 0.25 * kC4;                          // C2
        const auto saw = cycleOf (600, [] (int k) { return 1.0 / k; });
        const auto round = cycleOf (3, [] (int k) { return k == 1 ? 1.0 : 0.12 / k; });
        static constexpr double cents[7] = { -7.0, -2.4, 2.1, 7.2, -5.0, 5.0, 0.0 }, ratio[7] = { 1, 1, 1, 1, 2, 2, 3 }, level[7] = { 0.4, 0.42, 0.42, 0.4, 0.16, 0.16, 0.1 };
        for (int i = 0; i < 7; ++i)
        {
            Player p;
            p.hz = low * ratio[i]; p.cents = cents[i]; p.driftCents = 3.0; p.roughCents = 0.8; p.gain = level[i]; p.pan = i == 6 ? 0.0 : (i % 2 == 0 ? -0.7 : 0.7);
            play (t, *saw, p, (std::uint32_t) (291 + i), [i] (double s) { return 0.75 + 0.25 * wander (292, i, s / 6.0); });
        }
        sweep (t, st::dsp::SvfMode::lowPass, 1.5, [] (double s) { return 430.0 * std::exp2 (1.15 * wander (293, 1, s / 6.0)); });
        sweep (t, st::dsp::SvfMode::lowPass, 0.6, [] (double s) { return 1700.0 * std::exp2 (0.9 * wander (293, 1, s / 6.0)); });
        Player sub;
        sub.hz = 0.5 * low; sub.driftCents = 0.5; sub.gain = 0.09;
        play (t, *round, sub, 294, [] (double) { return 1.0; });
        Take surf (6.0);
        hiss (surf, 295, 1.0f, [] (double s) { return 0.16 * (0.7 + 0.4 * wander (296, 0, s / 6.0)); });
        sweep (surf, st::dsp::SvfMode::bandPass, 1.1, [] (double s) { return 520.0 * std::exp2 (1.3 * wander (296, 2, s / 6.0)); });
        t.add (surf, 1.0f);
        t.warm (1.5f, 0.15f);
        t.eq (Type::lowPass, 5500.0, 0.6);
        t.room (Room::hall, 3.0, 0.8, -0.4, 10.0, 0.3);
        return t.finish (36, 0.25, 0.3);
    } },
    { "Rising Air", []
    {
        // a wind that climbs from the ground into a chord: more and more of it is tone
        Take t (5.0);
        hiss (t, 301, 1.0f, [] (double s) { return path (s, { { 0.0, 0.08 }, { 2.4, 0.34 }, { 4.05, 0.8 }, { 4.2, 0.45 }, { 4.8, 0.02 } }); });
        auto climb = [] (double s) { return std::exp2 (4.0 * std::pow (juce::jlimit (0.0, 1.0, s / 4.1), 1.25) - 1.5 * ease ((s - 4.1) / 0.7)); };
        auto height = [climb] (double s) { return 0.5 * kC4 * climb (s); };
        Take high = t;
        sweep (t, st::dsp::SvfMode::bandPass, 3.2, height);
        sweep (high, st::dsp::SvfMode::bandPass, 7.0, [&] (double s) { return 1.5 * height (s) * (1.0 + 0.04 * std::sin (kTau * (0.8 + 1.6 * s) * s)); });
        t.add (high, 0.5f);
        t.eq (Type::lowPass, 5200.0, 0.6);
        // threads of tone inside, root, fifth and octave, each a little late or early
        const auto thread = cycleOf (6, [] (int k) { return std::pow (k, -1.5); });
        static constexpr double chord[9] = { 1.0, 1.0, 1.0, 1.4983, 1.4983, 2.0, 2.0, 0.5, 0.5 };
        Rng rng (302);
        for (int i = 0; i < 9; ++i)
        {
            double phase = rng.uni();
            const double off = chord[i] * std::exp2 (rng.in (-13.0, 13.0) / 1200.0), late = rng.in (-0.05, 0.05);
            const auto [gl, gr] = placed (rng.in (-0.85, 0.85), 0.085 / std::sqrt (chord[i]));
            for (int at = 0; at < t.size(); at += kStep)
            {
                const double s = at / kRate, inc = off * height (s + late) / kRate;
                const float g = (float) path (s, { { 0.0, 0.12 }, { 2.0, 0.55 }, { 4.0, 1.0 }, { 4.8, 0.0 } });
                const float* c = thread->cycle (0, Wavetable::levelFor (inc));
                for (int k = 0; k < juce::jmin (kStep, t.size() - at); ++k)
                {
                    const float v = g * c[(int) (phase * Wavetable::kSize)];
                    t.l[(size_t) (at + k)] += gl * v;
                    t.r[(size_t) (at + k)] += gr * v;
                    phase += inc;
                    phase -= std::floor (phase);
                }
            }
        }
        t.warm (1.3f, 0.06f);
        t.room (Room::hall, 3.0, 0.8, -0.15, 0.0, 0.6, 0.85);
        return t.finish (60, 0.05, 0.4);
    } },
    { "Field At Dusk", []
    {
        Take t (6.0);
        hiss (t, 311, 1.0f, [] (double s) { return 0.3 * (0.62 + 0.4 * wander (312, 0, s / 6.0)); });
        t.eq (Type::lowPass, 1100.0, 0.5);
        t.eq (Type::highPass, 95.0, 0.5);
        sweep (t, st::dsp::SvfMode::lowPass, 0.9, [] (double s) { return 430.0 * std::exp2 (1.0 * wander (312, 0, s / 6.0) + 0.3 * wander (312, 1, 3.0 * s / 6.0)); });
        Take leaves (6.0);
        hiss (leaves, 313, 1.0f, [] (double s) { return 0.07 * std::pow (juce::jmax (0.0, 0.45 + 0.6 * wander (312, 0, s / 6.0 - 0.02)), 2.0) * (0.75 + 0.25 * wander (314, 0, 7.0 * s / 6.0)); });
        leaves.eq (Type::bandPass, 2300.0, 0.5);
        t.add (leaves, 1.0f);
        // a long way off something hums: C and its fifth, never quite there
        static constexpr double hum[] = { 0.5, 0.75, 1.0, 1.5, 2.0, 3.0 };
        for (int k = 0; k < 6; ++k) breathe (t, kC4 * hum[k] * std::exp2 ((chance (317, k) - 0.5) * 8.0 / 1200.0), 1.2 + 0.6 * hum[k], 1.4 * (chance (318, k) - 0.5), (std::uint32_t) (3190 + k), [k] (double s) { return 0.05 / std::pow (0.6 + hum[k], 0.8) * std::pow (0.55 + 0.45 * wander (319, k, s / 6.0), 1.5); });
        Rng rng (315);
        for (int c = 0; c < 4; ++c)                             // crickets, each with its own song
        {
            const double hz = rng.in (2700.0, 3900.0), every = rng.in (0.52, 0.95), pulse = rng.in (0.026, 0.036), pan = rng.in (-0.95, 0.95), level = c == 0 ? 0.03 : rng.in (0.007, 0.017);
            const int pulses = 3 + c % 3;
            for (double s = rng.in (0.05, every); s < 5.8; s += every * rng.in (0.96, 1.05))
                for (int k = 0; k < pulses; ++k)
                {
                    const int from = (int) ((s + k * pulse) * kRate), n = (int) (0.62 * pulse * kRate);
                    const auto [gl, gr] = placed (pan, level * (0.6 + 0.4 * (k + 1.0) / pulses));
                    for (int i = 0; i < n && from + i < t.size(); ++i)
                    {
                        const double u = (double) i / n;
                        const float v = (float) (std::sin (kPi * u) * std::sin (kTau * hz * (1.0 - 0.012 * u) * i / kRate));
                        t.l[(size_t) (from + i)] += gl * v;
                        t.r[(size_t) (from + i)] += gr * v;
                    }
                }
        }
        for (int k = 0; k < 26; ++k)                               // twigs
        {
            const double s = rng.in (0.1, 5.7), hz = rng.in (600.0, 2200.0), t60 = rng.in (0.004, 0.014), level = 0.035 * rng.uni(), pan = rng.in (-0.9, 0.9);
            ring (t, s, hz, t60, level, pan, 0.8);
        }
        t.warm (1.1f, 0.05f);
        t.room (Room::ambience, 0.9, 0.8, -0.1, 14.0, 0.35);
        return t.finish (60, 0.2, 0.3);
    } },
    { "Rain Glass", []
    {
        Take t (5.5);
        hiss (t, 321, 1.0f, [] (double s) { return 0.014 * (0.85 + 0.2 * wander (322, 0, s / 5.5)); });
        t.eq (Type::highPass, 500.0, 0.6);
        t.eq (Type::lowPass, 3600.0, 0.6);
        // the bottles hum along when the drops keep coming
        static constexpr double hum[] = { 1, 1.5, 2, 3, 4, 5 };
        for (int k = 0; k < 6; ++k) breathe (t, kC4 * hum[k], 1.0 + 0.6 * hum[k], 1.5 * (chance (324, k) - 0.5), (std::uint32_t) (3250 + k), [k] (double s) { return 0.012 / std::pow (hum[k], 0.7) * (0.6 + 0.6 * wander (326, k, s / 5.5)); });
        Rng rng (323);
        static constexpr double bottle[] = { 2, 3, 4, 5, 6, 8, 9, 12 };
        for (double s = 0.02; s < 5.0; s += 0.008 + 0.085 * rng.uni())
        {
            const double size = std::pow (rng.uni(), 2.5), pan = rng.in (-0.95, 0.95);
            if (rng.uni() < 0.45f)                              // on glass
            {
                const double which = bottle[(size_t) (rng.uni() * 7.99f)], hz = kC4 * which * std::exp2 (rng.in (-12.0, 12.0) / 1200.0), level = 0.05 + 0.2 * size, long60 = rng.in (0.25, 1.1);
                ring (t, s, hz, long60, level, pan);
                ring (t, s, hz * 2.71, 0.35 * long60, 0.28 * level, pan);
                ring (t, s, hz * 4.95, 0.15 * long60, 0.08 * level, pan);
            }
            else                                                // into water: the bubble rises in pitch as it closes
            {
                const double from = rng.in (420.0, 1900.0), rise = rng.in (0.15, 0.6), t60 = rng.in (0.035, 0.13);
                const auto [gl, gr] = placed (pan, 0.03 + 0.18 * size);
                const int at = (int) (s * kRate), n = juce::jmin (t.size() - at, (int) (1.2 * t60 * kRate));
                double phase = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    const double u = i / (t60 * kRate);
                    phase += kTau * from * (1.0 + rise * u) / kRate;
                    const float v = (float) (std::sin (phase) * std::exp (-6.9 * u) * juce::jmin (1.0, i / 24.0));
                    t.l[(size_t) (at + i)] += gl * v;
                    t.r[(size_t) (at + i)] += gr * v;
                }
            }
        }
        t.warm (0.9f, 0.06f);
        t.room (Room::chamber, 2.2, 0.7, -0.15, 8.0, 0.5);
        return t.finish (60, 0.03, 0.4);
    } },
    { "Singing Bowl", []
    {
        Take t (6.0);
        struct Mode { double ratio, level, t60, beat; };
        static constexpr Mode modes[] = { { 1.0, 1.0, 16.0, 0.9 }, { 2.76, 0.5, 9.0, 1.7 }, { 5.18, 0.24, 5.0, 2.6 }, { 8.16, 0.10, 2.8, 3.7 }, { 11.6, 0.05, 1.6, 4.6 }, { 15.4, 0.025, 0.9, 6.0 } };
        int i = 0;
        for (auto& m : modes)
        {
            ring (t, 0.0, m.ratio * kC4 - 0.5 * m.beat, m.t60, 0.55 * m.level, -0.55, 0.3 * i);
            ring (t, 0.0, m.ratio * kC4 + 0.5 * m.beat, m.t60, 0.5 * m.level, 0.55, 0.3 * i + 1.0);
            const double level = 0.10 * m.level;
            breathe (t, m.ratio * kC4, 3.0 + 2.0 * i, 0.0, (std::uint32_t) (331 + i), [level] (double s) { return level * (1.0 - std::exp (-s / 0.4)); });
            ++i;
        }
        t.shape ([] (double s) { return path (s, { { 0.0, 0.12 }, { 0.5, 0.35 }, { 1.7, 1.0 }, { 3.0, 1.15 }, { 6.0, 1.0 } }) * (1.0 - std::exp (-s / 0.006)); });
        Take stick (6.0);
        hiss (stick, 337, 0.6f, [] (double s) { return 0.05 * path (s, { { 0.0, 0.0 }, { 0.6, 0.9 }, { 2.4, 1.0 }, { 3.3, 0.0 } }) * (0.75 + 0.25 * std::sin (kTau * 1.1 * s)); });
        stick.eq (Type::bandPass, 1900.0, 0.9);
        t.add (stick, 0.6f);
        t.warm (0.6f);
        t.room (Room::hall, 3.2, 0.7, -0.1, 18.0, 0.38);
        return t.finish (60, 0.002, 1.1);
    } },
    { "Amber Keys", []
    {
        // a tine swinging in front of a pickup: nearer than half way it bites
        Take t (5.0);
        const double w = kTau * kC4 / kRate;
        for (int i = 0; i < t.size(); ++i)
        {
            const double s = i / kRate, swing = std::exp (-s / 1.35) * 0.82 + std::exp (-s / 0.16) * 0.3;
            const double x = swing * std::sin (w * i) * (1.0 - std::exp (-s / 0.0012)) + 0.05 * std::exp (-s / 0.35) * std::sin (2.0 * w * i * 1.0007);
            const double y = 1.0 / (1.0 + juce::square (1.35 * (x + 0.36)));
            t.l[(size_t) i] = t.r[(size_t) i] = (float) (y - 1.0 / (1.0 + juce::square (1.35 * 0.36)));
        }
        ring (t, 0.0005, 6.89 * kC4, 0.55, 0.07, -0.1);
        ring (t, 0.0005, 6.93 * kC4, 0.35, 0.05, 0.2);
        ring (t, 0.0005, 17.3 * kC4, 0.12, 0.03, 0.0);
        for (int k = 0; k < 4; ++k) { static constexpr double hz[4] = { 84, 151, 266, 498 }; ring (t, 0.0, hz[k], 0.07, 0.05 / (1 + k), 0.0, 0.6); }
        t.eq (Type::highPass, 60.0, 0.7);
        t.eq (Type::peak, 420.0, 0.8, -1.5);
        t.eq (Type::highShelf, 3000.0, 0.7, 3.0);
        t.warm (0.85f, 0.12f);
        for (int i = 0; i < t.size(); ++i)                      // from side to side
        {
            const float side = 0.22f * (float) (std::sin (kTau * 4.7 * i / kRate) * ease (i / (0.3 * kRate)));
            t.l[(size_t) i] *= 1.0f + side;
            t.r[(size_t) i] *= 1.0f - side;
        }
        Take second = t;
        second.wobble (3.5, 0.5, 341);
        std::swap (second.l, second.r);
        t.add (second, 0.35f);
        t.room (Room::plate, 1.4, 0.4, 0.0, 10.0, 0.18);
        return t.finish (60, 0.0006, 1.0);
    } },
};

//==============================================================================
/** Makes each of them once, when it is first asked for; whoever asks for the same one meanwhile waits, others do not. */
template <typename Content, typename Maker, size_t N> class Shelf
{
public:
    explicit Shelf (const Maker (&list)[N]) noexcept : makers (list) {}
    juce::StringArray names() const { juce::StringArray a; for (auto& m : makers) a.add (m.name); return a; }
    template <typename Make> std::shared_ptr<const Content> get (const juce::String& name, Make&& make)
    {
        size_t i = 0;
        for (size_t k = 0; k < N; ++k) if (name == makers[k].name) { i = k; break; }
        auto& s = slots[i];
        const std::lock_guard<std::mutex> hold (s.lock);
        if (s.content == nullptr) s.content = make (makers[i]);
        return s.content;
    }
private:
    struct Slot { std::mutex lock; std::shared_ptr<const Content> content; };
    const Maker (&makers)[N];
    std::array<Slot, N> slots;
};
auto& tables()  { static Shelf<Wavetable, TableMaker, std::size (tableMakers)> s (tableMakers); return s; }
auto& spectra() { static Shelf<Spectrum, SpectrumMaker, std::size (spectrumMakers)> s (spectrumMakers); return s; }
auto& samples() { static Shelf<SampleData, SampleMaker, std::size (sampleMakers)> s (sampleMakers); return s; }
}

namespace factory
{
    juce::StringArray tableNames()    { return tables().names(); }
    juce::StringArray spectrumNames() { return spectra().names(); }
    juce::StringArray sampleNames()   { return samples().names(); }
    std::shared_ptr<const Wavetable> table (const juce::String& name)
    {
        return tables().get (name, [] (const TableMaker& m) { Bench b; return Wavetable::build (m.name, m.make (b)); });
    }
    std::shared_ptr<const Spectrum> spectrum (const juce::String& name) { return spectra().get (name, [] (const SpectrumMaker& m) { return makeSpectrum (m); }); }
    std::shared_ptr<const SampleData> sample (const juce::String& name)
    {
        return samples().get (name, [] (const SampleMaker& m)
        {
            const juce::ScopedNoDenormals noDenormals;
            auto s = std::const_pointer_cast<SampleData> (m.make());
            s->name = m.name;
            return std::shared_ptr<const SampleData> (s);
        });
    }
}

} // namespace stsynth
